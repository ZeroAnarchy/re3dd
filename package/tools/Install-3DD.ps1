param([string]$GamePath, [switch]$Quiet, [switch]$Update)
# 3DD 1.60, Windows PowerShell 5.1. The full installer and the 1.50 updater share this file.
# Only a complete release manifest is written to the game. The two update lists describe
# the files in this download and never serve as an ownership or deletion list.
$ErrorActionPreference = 'Stop'
$tools = $PSScriptRoot
$root = Split-Path $tools -Parent
$delta = $Update -or [IO.File]::Exists("$tools\Update-3DD.ps1") -or [IO.Directory]::Exists("$tools\full") -or [IO.Directory]::Exists("$tools\lite")
$isRu = (Get-UICulture).TwoLetterISOLanguageName -in @('ru','uk','be','kk')
$builds = [ordered]@{
  GOG   = @('F6AB367F757E6EE76695BC0D3E26957FB4E0A72A6E29F69CB3BC90EFD35123EC','E409166C7D70C40A561412057E48F16979F37CBF20FA18977D9DB00DE0127A8B')
  Steam = @('CA2E08CD59BF0D4729CFB1D969E1DCD791C3F65F865D9731CB50E2B98C81144F','6A43DCB1BB045B173A6D52AB3E1DE4895CDF6B1246F23EEE73EA874951F16EDA')
}
$ddrawHash = '0058B1EDDA05C709702D0CB5346EB866F34FF780DB52EAE27C5495A20C0CA1B9'
$dll150 = '5a7b9512d586b4234fa863050a81422c0e81f14acf19a74371c6393751c6d61c'
$base150 = @{
  full = '3b17f02e32712d3050c33c4c088e0cb32efe88e7b6f8a313739b627fa81f0434'
  lite = 'bc836ad3f78a1e9121af8078cd60fca4a1d2cbf85b4cf0b132cfee90d068cbe5'
}
$sha = [Security.Cryptography.SHA256]::Create()
$lock = $null
function L([string]$en, [string]$ru) { if ($isRu) { $ru } else { $en } }
function Say([string]$s, [string]$color='Gray') { Write-Host $s -ForegroundColor $color }
function Finish([int]$code) {
  if ($lock) { $lock.Dispose() }
  if (-not $Quiet) { [void](Read-Host (L 'Press Enter to close this window' 'Нажмите Enter, чтобы закрыть окно')) }
  exit $code
}
function Confirm-Step([string]$s) { if ($Quiet) { return $true }; return (Read-Host "$s (Y/N)") -match '^\s*[YyДд]' }
function Get-Digest([string]$path) {
  $f = [IO.File]::OpenRead($path)
  try { return [BitConverter]::ToString($sha.ComputeHash($f)).Replace('-','') } finally { $f.Dispose() }
}
# Never Join-Path or Resolve-Path against an unchecked drive: Steam's libraryfolders.vdf and
# the uninstall registry often contain old or removable drives, even for a working GOG game.
function Resolve-GameFolder([string]$candidate) {
  if ([string]::IsNullOrWhiteSpace($candidate)) { return }
  try {
    $p = $candidate.Trim().Trim('"').Trim()
    if (-not [IO.Path]::IsPathRooted($p)) { $p = [IO.Path]::Combine($PWD.ProviderPath, $p) }
    $p = [IO.Path]::GetFullPath($p)
    if ([IO.File]::Exists($p) -and [IO.Path]::GetFileName($p) -in @('ResidentEvil3.exe','RE3Launcher.exe','4249120_Launcher.exe','RE3_MERCE.exe')) {
      $p = [IO.Path]::GetDirectoryName($p)
    }
    if (-not [IO.Directory]::Exists($p)) { return }
    $p = $p.TrimEnd('\')
    if ([IO.File]::Exists("$p\ResidentEvil3.exe")) { return $p }
    if ([IO.File]::Exists("$p\english\ResidentEvil3.exe")) { return "$p\english" }
  } catch { return }
}
function Get-SteamFolders([string]$steam) {
  if (-not $steam) { return }
  $libs = @($steam.Replace('/','\'))
  try {
    $vdf = "$steam\steamapps\libraryfolders.vdf"
    if ([IO.File]::Exists($vdf)) {
      foreach ($m in [regex]::Matches([IO.File]::ReadAllText($vdf), '"path"\s+"([^"]+)"')) {
        $libs += $m.Groups[1].Value.Replace('\\','\')
      }
    }
  } catch { }  # A locked or malformed library list doesn't invalidate the main Steam directory.
  foreach ($lib in $libs) {
    try {
      if (-not [IO.Directory]::Exists($lib)) { continue }
      $acf = "$lib\steamapps\appmanifest_4249120.acf"
      if (-not [IO.File]::Exists($acf)) { continue }
      $m = [regex]::Match([IO.File]::ReadAllText($acf), '"installdir"\s+"([^"\\/]+)"')
      if ($m.Success) { "$lib\steamapps\common\$($m.Groups[1].Value)" }
    } catch { continue }
  }
}
function Select-GameFolder([string]$requested) {
  $options = [ordered]@{}
  $manual = L 'Choose the English GOG or Steam folder (4249120_Biohazard3 or its english folder).' 'Выберите папку английской версии GOG или Steam (4249120_Biohazard3 или вложенную папку english).'
  if ($requested) {
    $path = Resolve-GameFolder $requested
    if ($path) { return $path }
    if ($Quiet) { throw "$manual $requested" }
    Say ((L 'Game not found in ' 'Игра не найдена в ') + $requested) Yellow
  } else {
    $near = Resolve-GameFolder ([IO.Path]::GetDirectoryName($root))
    if ($near -and (-not $delta -or [IO.File]::Exists("$near\3DD-Mod\installed-files.sha256"))) { return $near }
    foreach ($key in 'HKLM:\SOFTWARE\WOW6432Node\GOG.com\Games\1266089300','HKLM:\SOFTWARE\GOG.com\Games\1266089300') {
      $path = Resolve-GameFolder (Get-ItemProperty -LiteralPath $key -ErrorAction SilentlyContinue).path
      if ($path) { $options[$path]='GOG' }
    }
    foreach ($key in 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 4249120','HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 4249120') {
      $path = Resolve-GameFolder (Get-ItemProperty -LiteralPath $key -ErrorAction SilentlyContinue).InstallLocation
      if ($path) { $options[$path]='Steam' }
    }
    foreach ($p in Get-SteamFolders (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath) {
      $path = Resolve-GameFolder $p
      if ($path) { $options[$path]='Steam' }
    }
    if ($Quiet -and $options.Count -eq 1) { return @($options.Keys)[0] }
    if ($options.Count -and -not $Quiet) {
      $paths = @($options.Keys)
      for ($i=0; $i -lt $paths.Count; $i++) {
        $p = $paths[$i]
        $tag = if ([IO.File]::Exists("$p\3DD-Mod\version.txt")) { Get-Content -LiteralPath "$p\3DD-Mod\version.txt" -TotalCount 1 -ErrorAction SilentlyContinue } else { '' }
        Say ("  {0}) {1} {2}  {3}" -f ($i+1),$options[$p],$p,$tag)
      }
      Say (L '  0) Choose another folder' '  0) Выбрать другую папку')
      while ($true) {
        $num = Read-Host (L 'Choose a folder number or press Enter to cancel' 'Введите номер папки или нажмите Enter для отмены')
        if ([string]::IsNullOrWhiteSpace($num)) { Finish 0 }
        if ($num -eq '0') { break }
        if ($num -match '^[1-9]\d{0,2}$' -and [int]$num -le $paths.Count) { return $paths[[int]$num-1] }
      }
    }
  }
  if ($Quiet) { throw $manual }
  Say $manual
  Add-Type -AssemblyName System.Windows.Forms
  $dialog = New-Object System.Windows.Forms.FolderBrowserDialog
  $dialog.Description = $manual
  $dialog.ShowNewFolderButton = $false
  try {
    while ($dialog.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
      $p = Resolve-GameFolder $dialog.SelectedPath
      if ($p) { return $p }
      Say ((L 'ResidentEvil3.exe not found in ' 'Файл ResidentEvil3.exe не найден в ') + $dialog.SelectedPath) Yellow
    }
    Finish 0
  } finally { $dialog.Dispose() }
}
function Assert-GameClosed {
  $running = @(Get-Process -Name ResidentEvil3,RE3_MERCE,RE3Launcher,4249120_Launcher -ErrorAction SilentlyContinue | Where-Object {
    $_.Path -and ($_.Path.StartsWith("$GamePath\", [StringComparison]::OrdinalIgnoreCase) -or ($edition -eq 'Steam' -and $_.Path -eq "$parent\4249120_Launcher.exe"))
  })
  if ($running.Count) { throw (L 'Close the game and launcher, then try again.' 'Закройте игру и лаунчер, затем повторите установку.') }
}
# Explicit ownership boundary. An old list must never grant removal rights to saves, game files or player-supplied media.
$payloadRx = '^(?:d3d9\.dll|pilot\.ini|ui-raw16\.txt|(?:model-pack|ui-pack|pack)\\[a-z0-9_+.-]+(?:\\[a-z0-9_+.-]+)*|3DD-Movies\\README-movies\.(?:en|ru)\.txt|3DD-Voice\\(?:README-voice\.(?:en|ru)\.txt|clips\.tsv|speakers\.ini))$'
$serviceRx = '^(?:bio3\.ini|3DD-Mod\\(?:installed-files\.sha256|Uninstall-3DD\.ps1|Uninstall\.cmd|version\.txt|README\.txt|ПРОЧТИ\.txt|(?:bio3\.ini|d3d9\.dll|pilot\.ini)\.original))$'
function Read-Manifest([string]$path) {
  $list = @{}
  foreach ($line in [IO.File]::ReadAllLines($path)) {
    if (-not $line.Trim()) { continue }
    $f = $line.Split([char]9)
    if ($f.Count -ne 3 -or $f[0] -notmatch '^[0-9A-F]{64}$' -or $f[1] -notmatch '^\d{1,12}$' -or
        $f[2] -notmatch $payloadRx -or $f[2] -match '\.(?:\\|$)' -or $list.ContainsKey($f[2])) { throw "Invalid manifest $path" }
    $list[$f[2]] = [pscustomobject]@{ Path=$f[2]; Hash=$f[0]; Size=[int64]$f[1] }
  }
  return $list
}
function Assert-RegularPath([string]$path) {
  # Skip already checked parents during this pass; the caller resets the cache before committing.
  while ($path.Length -gt $GamePath.Length -and $seen.Add($path)) {
    try {
      if ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) { throw "Link under the game folder: $path" }
    } catch [IO.FileNotFoundException] { } catch [IO.DirectoryNotFoundException] { }
    $path = [IO.Path]::GetDirectoryName($path)
  }
}
function Assert-Required([string]$path) {
  if (-not [IO.File]::Exists($path)) { throw ((L 'Missing file. ' 'Отсутствует файл. ') + $path) }
}
function Assert-FullManifest($list) {
  foreach ($key in 'pilot.ini','d3d9.dll','ui-raw16.txt','model-pack\actors.txt') {
    if (-not $list.ContainsKey($key)) { throw "Incomplete files.sha256 ($key)" }
  }
  if (-not ($list.Keys -like 'pack\*') -or -not ($list.Keys -like 'ui-pack\*')) { throw 'Incomplete files.sha256 (2D)' }
}

# Binary-preserving INI edits, including Cyrillic in local Windows encodings.
$latin = [Text.Encoding]::GetEncoding(28591)
function Read-Ini([string]$path) {
  $bytes = [IO.File]::ReadAllBytes($path)
  if ($bytes -contains 0) { throw ((L 'Expected a single-byte or UTF-8 configuration. ' 'Нужна однобайтовая кодировка или UTF-8. ') + $path) }
  return $latin.GetString($bytes)
}
function Get-IniSection([string]$s, [string]$section) {
  $m = [regex]::Match($s,"(?ims)^(?:\xEF\xBB\xBF)?[ \t]*\[$section\][ \t]*\r?$.*?(?=^[ \t]*\[|\z)")
  if (-not $m.Success) { throw "Missing [$section] in the configuration" }
  return $m
}
function Get-Render([string]$s) {
  $s = (Get-IniSection $s 'pilot').Value
  $mw = [regex]::Match($s,'(?im)^[ \t]*render_width[ \t]*=[ \t]*(\d+)')
  $mh = [regex]::Match($s,'(?im)^[ \t]*render_height[ \t]*=[ \t]*(\d+)')
  $w = if ($mw.Success) { [int]$mw.Groups[1].Value } else { 2560 }
  $h = if ($mh.Success) { [int]$mh.Groups[1].Value } else { 1920 }
  if ($w -lt 640 -or $w -gt 4096 -or $w%4 -or $w*3 -ne $h*4) { return 2560,1920 }
  return $w,$h
}
function Set-Render([string]$s, [int]$w, [int]$h) {
  $section = Get-IniSection $s 'pilot'
  $text = [regex]::Replace($section.Value,'(?im)^[ \t]*render_(?:width|height)[ \t]*=[^\r\n]*(?:\r?\n|$)','')
  if ($w -ne 2560 -or $h -ne 1920) {
    $nl = [Environment]::NewLine
    $text = [regex]::Replace($text,'(?im)\[pilot\][ \t]*(?=\r?$)',"[pilot]$($nl)render_width=$w$($nl)render_height=$h")
  }
  return $s.Remove($section.Index,$section.Length).Insert($section.Index,$text)
}
function Set-BioRender([string]$s, [int]$w, [int]$h) {
  $values = @{Width=$w;Height=$h}
  $section=Get-IniSection $s 'Fullscreen'
  $text=$section.Value
  foreach ($key in $values.Keys) {
    $rx = "(?im)^([ \t]*$key[ \t]*=[ \t]*)\d+"
    if (-not [regex]::IsMatch($text,$rx)) { throw "Missing $key in bio3.ini" }
    $text = [regex]::Replace($text,$rx,('$'+'{1}'+$values[$key]))
  }
  return $s.Remove($section.Index,$section.Length).Insert($section.Index,$text)
}
# All pending files are on the game volume. Moving old -> backup and new -> target
# avoids modifying files in place, and rollback works on file systems without ReplaceFile.
function Add-Change([string]$rel, [string]$source, [string]$hash, [int64]$size, [byte[]]$bytes=$null) {
  if ($rel -notmatch $payloadRx -and $rel -notmatch $serviceRx) { throw "Unexpected destination $rel" }
  $dst = "$GamePath\$rel"
  Assert-RegularPath $dst
  if ([IO.Directory]::Exists($dst)) { throw "File expected at $dst" }
  if ($bytes) { $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-',''); $size=$bytes.Length }
  if ($source) {
    $info = [IO.FileInfo]::new($source)
    if (-not $info.Exists -or $info.Length -ne $size -or ($info.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Missing or corrupt source $rel" }
  }
  $before = '-'
  if ([IO.File]::Exists($dst)) {
    $before = Get-Digest $dst
    if ($before -eq $hash) { return }
  }
  $plan.Add([pscustomobject]@{ Path=$rel; Source=$source; Before=$before; After=$hash; Size=$size; Bytes=$bytes })
}
function Add-ServiceFile([string]$rel, [string]$source) {
  Assert-Required $source
  Add-Change $rel $source (Get-Digest $source) ([IO.FileInfo]::new($source).Length)
}
function Clear-Transaction {
  if (-not [IO.Directory]::Exists($pending)) { return }
  # Stage cleanup must never follow a link or remove another program's files.
  foreach ($f in [IO.Directory]::GetFileSystemEntries($pending)) {
    $name = [IO.Path]::GetFileName($f)
    if ($name -notmatch '^(?:new|old)-[0-9]+$|^(?:changes|directories|applied|active)$' -or
        ([IO.File]::GetAttributes($f) -band ([IO.FileAttributes]::ReparsePoint -bor [IO.FileAttributes]::Directory))) { throw "Unexpected file in $pending" }
  }
  # Always remove the in-progress marker first once a rollback or commit has finished.
  [IO.File]::Delete("$pending\active")
  foreach ($f in [IO.Directory]::GetFiles($pending)) { [IO.File]::Delete($f) }
  [IO.Directory]::Delete($pending)
}
function Restore-Transaction {
  if (-not [IO.Directory]::Exists($pending)) { return }
  if ([IO.File]::Exists("$pending\active") -and -not [IO.File]::Exists("$pending\applied")) {
    Say (L 'Restoring the previous files after an interrupted installation...' 'Восстанавливаем прежние файлы после прерванной установки…') Yellow
    $seen.Clear()
    $rows = [IO.File]::ReadAllLines("$pending\changes")
    for ($i=$rows.Count-1; $i -ge 0; --$i) {
      $rel,$before,$after = $rows[$i].Split([char]9)
      if (($rel -notmatch $payloadRx -and $rel -notmatch $serviceRx) -or $rel -match '\.(?:\\|$)' -or
          $before -notmatch '^(-|[0-9A-F]{64})$' -or $after -notmatch '^(-|[0-9A-F]{64})$') { throw 'Invalid transaction record' }
      $dst="$GamePath\$rel"; $orig="$pending\old-$i"; $next="$pending\new-$i"
      if ($before -ne '-' -and -not [IO.File]::Exists($orig)) { continue } # Not yet moved, or already restored.
      Assert-RegularPath $dst
      if ($before -ne '-') {
        Assert-RegularPath $orig
        if ((Get-Digest $orig) -ne $before) { throw "Incorrect backup checksum $rel" }
      }
      if ([IO.File]::Exists($dst)) {
        if ([IO.File]::Exists($next) -and $before -eq '-') { continue } # Existing file created by somebody else, never touched.
        if ((Get-Digest $dst) -ne $after) { throw "A file changed during recovery. $dst" }
        [IO.File]::Delete($dst)
      }
      if ($before -ne '-') { [IO.File]::Move($orig,$dst) }
    }
    foreach ($rel in [IO.File]::ReadAllLines("$pending\directories")) {
      if ("$rel\placeholder" -notmatch $payloadRx -and $rel -notin @('3DD-Movies','3DD-Voice')) { continue }
      if ($rel -match '\.(?:\\|$)') { continue }
      $dir = "$GamePath\$rel"
      Assert-RegularPath $dir
      if ([IO.Directory]::Exists($dir) -and -not [IO.Directory]::GetFileSystemEntries($dir).Length) { [IO.Directory]::Delete($dir) }
    }
    Say (L 'Previous files restored.' 'Прежние файлы восстановлены.')
  }
  Clear-Transaction
}
function Invoke-Transaction {
  if (-not $plan.Count) { return }
  $drive = [IO.DriveInfo]::new([IO.Path]::GetPathRoot($GamePath))
  $need = [int64](64MB)
  foreach ($op in $plan) { $need += $op.Size + 4096 }
  if ($drive.AvailableFreeSpace -lt $need) {
    $gb=[math]::Ceiling($need/100MB)/10
    throw (L "At least $gb GiB must be free on $($drive.Name)" "На диске $($drive.Name) нужно освободить не менее $gb ГиБ.")
  }
  $rows = [Collections.Generic.List[string]]::new()
  $dirs = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
  $tab=[char]9
  [void][IO.Directory]::CreateDirectory($pending)
  try {
    Say (L 'Checking and staging files...' 'Проверяем и подготавливаем файлы…')
    for ($i=0; $i -lt $plan.Count; ++$i) {
      $op=$plan[$i]; $next="$pending\new-$i"
      if (-not $Quiet -and $i%100 -eq 0) { Write-Progress -Activity '3DD' -Status "$i / $($plan.Count)" -PercentComplete (100*$i/$plan.Count) }
      if ($op.After -ne '-') {
        if ($op.Bytes) { [IO.File]::WriteAllBytes($next,$op.Bytes) }
        else { [IO.File]::Copy($op.Source,$next); [IO.File]::SetAttributes($next,[IO.FileAttributes]::Normal) }
        if ((Get-Digest $next) -ne $op.After) { throw ((L 'Checksum error. ' 'Ошибка контрольной суммы. ') + $op.Path) }
        $dir = [IO.Path]::GetDirectoryName($op.Path)
        while ($dir -and -not [IO.Directory]::Exists("$GamePath\$dir") -and $dirs.Add($dir)) { $dir = [IO.Path]::GetDirectoryName($dir) }
      }
      $rows.Add($op.Path+$tab+$op.Before+$tab+$op.After)
    }
    if (-not $Quiet) { Write-Progress -Activity '3DD' -Completed }
    [IO.File]::WriteAllLines("$pending\changes", $rows.ToArray())
    [IO.File]::WriteAllLines("$pending\directories", [string[]]@($dirs | Sort-Object Length -Descending))
    Assert-GameClosed
    [IO.File]::WriteAllText("$pending\active",'1')
    Say (L 'Applying verified files...' 'Устанавливаем проверенные файлы…')
    $seen.Clear()
    for ($i=0; $i -lt $plan.Count; ++$i) {
      $op=$plan[$i]; $dst="$GamePath\$($op.Path)"
      Assert-RegularPath $dst
      if ($op.Before -ne '-') {
        if ((Get-Digest $dst) -ne $op.Before) { throw "Destination changed during setup. $dst" }
        [IO.File]::Move($dst,"$pending\old-$i")
      }
      if ($op.After -ne '-') {
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dst))
        [IO.File]::Move("$pending\new-$i",$dst)
        if ($delta -and (Get-Digest $dst) -ne $op.After) { throw "Write verification failed. $dst" }
      }
    }
    [IO.File]::WriteAllText("$pending\applied",'1')
  } catch {
    $err = $_.Exception.Message
    try { Restore-Transaction }
    catch { throw "$err / $($_.Exception.Message) / $pending" }
    throw $err
  }
  try { Clear-Transaction }
  catch { Say (L "The installation succeeded. Run setup again to finish cleanup. $pending" "Установка завершена. Для удаления временных файлов повторите запуск. $pending") Yellow }
}

# Only a verified, unmodified 1.50 Full or Lite manifest can authorize a delta.
function Add-UpdateFiles {
  $wrong = L 'This update requires 3DD 1.50 Full or Lite. Please use the complete 1.60 installer for this copy.' 'Для обновления нужна 3DD 1.50 Full или Lite. Для этой копии используйте полную сборку 1.60.'
  foreach ($path in $installed,"$modDir\version.txt","$GamePath\pilot.ini","$GamePath\d3d9.dll") {
    Assert-RegularPath $path
    if (-not [IO.File]::Exists($path)) { throw $wrong }
  }
  $current = [IO.File]::ReadAllText("$modDir\version.txt").Trim()
  $was = Get-Digest $installed
  $kind = if ($current -match '^1\.(50|60) Lite ') { 'lite' } else { 'full' }
  $meta = "$tools\$kind"
  $target = "$meta\files.sha256"
  $version = [IO.File]::ReadAllText("$meta\version.txt").Trim()
  $already = ($current -eq $version -and $was -eq (Get-Digest $target))
  if (-not $already -and ($current -notmatch '^1\.50( Lite)? \(12\.11\.2026, d3d9\.dll 5a7b9512\)$' -or $was -ne $base150[$kind] -or
      (Get-Digest "$GamePath\d3d9.dll") -ne $dll150)) { throw $wrong }
  $base = Read-Manifest $installed
  $final = Read-Manifest $target
  Assert-FullManifest $final
  Assert-Release $final $version $kind
  $common = Read-Manifest "$tools\files.sha256"
  $special = Read-Manifest "$meta\changes.sha256"
  foreach ($rel in $special.Keys) { if ($common.ContainsKey($rel)) { throw "Duplicate update entry $rel" } }
  if (-not $common.ContainsKey('d3d9.dll') -or $common.ContainsKey('pilot.ini') -or $special.ContainsKey('pilot.ini')) { throw 'Incorrect update manifest' }
  # Check membership in both directions. Missing changes, undeclared removals and an
  # edition mix-up must stop here, even when they involve a shared file of the same size.
  foreach ($rel in $base.Keys) {
    if (-not $final.ContainsKey($rel)) { throw "Missing 1.50 file in new list. $rel" }
    if ($rel -eq 'pilot.ini') { continue }
    if (-not $common.ContainsKey($rel) -and -not $special.ContainsKey($rel)) {
      if ($base[$rel].Hash -ne $final[$rel].Hash -or $base[$rel].Size -ne $final[$rel].Size) { throw "Incomplete update. $rel" }
      $asset = [IO.FileInfo]::new("$GamePath\$rel")
      if (-not $asset.Exists -or ($asset.Length -ne $base[$rel].Size -and $rel -ne '3DD-Voice\speakers.ini')) { throw "$wrong ($rel)" }
    }
  }
  foreach ($rel in $final.Keys) {
    if (-not $base.ContainsKey($rel) -and -not $common.ContainsKey($rel) -and -not $special.ContainsKey($rel)) { throw "Missing update payload. $rel" }
  }
  foreach ($set in @($common,$special)) {
    $from = if ([object]::ReferenceEquals($set,$common)) { "$root\files" } else { "$meta\files" }
    foreach ($e in $set.Values) {
      $rel = $e.Path
      if (-not $final.ContainsKey($rel) -or $e.Hash -ne $final[$rel].Hash -or $e.Size -ne $final[$rel].Size) { throw "Inconsistent update. $rel" }
      $dst = "$GamePath\$rel"
      Assert-RegularPath $dst
      if ($base.ContainsKey($rel)) {
        if (-not [IO.File]::Exists($dst) -or (Get-Digest $dst) -ne $base[$rel].Hash) { throw "$wrong ($rel)" }
      } elseif ([IO.File]::Exists($dst) -or [IO.Directory]::Exists($dst)) {
        throw ((L 'A new file conflicts with an existing file. Nothing was replaced. ' 'Есть посторонний файл с тем же именем. Файлы не заменялись. ') + $rel)
      }
      if (-not $already) { Add-Change $rel "$from\$rel" $e.Hash $e.Size }
    }
  }
  if ($already) { Say (L "3DD $version is already installed." "3DD $version уже установлена.") Green; return }
  Say "3DD 1.50 $kind -> $version"
  Add-Metadata $meta $meta
}
function Assert-Release($list, [string]$version, [string]$kind) {
  if ($version -notmatch '^1\.60( Lite)? \(\d\d\.\d\d\.\d\d\d\d, d3d9\.dll ([0-9a-f]{8})\)$' -or
      ([bool]$Matches[1] -ne ($kind -eq 'lite')) -or $Matches[2] -ne $list['d3d9.dll'].Hash.Substring(0,8)) { throw "Unexpected 3DD version. $version" }
}
function Add-Metadata([string]$meta, [string]$docs) {
  foreach ($n in 'Uninstall-3DD.ps1','Uninstall.cmd') { Add-ServiceFile "3DD-Mod\$n" "$tools\$n" }
  foreach ($n in 'README.txt','ПРОЧТИ.txt') { Add-ServiceFile "3DD-Mod\$n" "$docs\$n" }
  Add-ServiceFile '3DD-Mod\installed-files.sha256' "$meta\files.sha256"
  Add-ServiceFile '3DD-Mod\version.txt' "$meta\version.txt"
}
function Add-FullFiles {
  $version = [IO.File]::ReadAllText("$tools\version.txt").Trim()
  $lite = $version -match '^1\.60 Lite '
  $kind = if ($lite) { 'lite' } else { 'full' }
  $final = Read-Manifest "$tools\files.sha256"
  Assert-FullManifest $final
  Assert-Release $final $version $kind
  Assert-RegularPath $installed
  $upgrade = [IO.File]::Exists($installed)
  $old = if ($upgrade) { Read-Manifest $installed } else { @{} }
  $pilot = "$GamePath\pilot.ini"
  $bio = "$GamePath\bio3.ini"
  $packagePilot = "$root\files\pilot.ini"
  Assert-RegularPath $pilot
  Assert-RegularPath $bio
  if ((Get-Digest $packagePilot) -ne $final['pilot.ini'].Hash) { throw 'Incorrect pilot.ini in this download' }
  $renderW,$renderH = Get-Render (Read-Ini $packagePilot)
  if (-not [IO.File]::Exists("$modDir\bio3.ini.original")) { Add-ServiceFile '3DD-Mod\bio3.ini.original' $bio }
  if (-not $upgrade) {
    foreach ($n in 'pilot.ini','d3d9.dll') {
      $p = "$GamePath\$n"
      Assert-RegularPath $p
      if ([IO.File]::Exists($p) -and -not [IO.File]::Exists("$modDir\$n.original") -and (Get-Digest $p) -ne $final[$n].Hash) {
        Add-ServiceFile "3DD-Mod\$n.original" $p
      }
    }
  }
  if ($upgrade -and [IO.File]::Exists($pilot)) {
    $s = Read-Ini $pilot
    $oldW,$oldH = Get-Render $s
    $wasLite = if ([IO.File]::Exists("$modDir\version.txt")) { [IO.File]::ReadAllText("$modDir\version.txt") -match '^\d+\.\d+ Lite ' } else { $oldW -eq 1440 -and $oldH -eq 1080 }
    if ($wasLite -ne $lite) {
      $s = Set-Render $s $renderW $renderH
      Add-Change 'pilot.ini' '' '' 0 ($latin.GetBytes($s))
    } else { $renderW=$oldW; $renderH=$oldH }
    Say (L 'Keeping 3DD preferences.' 'Сохраняем настройки 3DD.')
  } else { Add-ServiceFile 'pilot.ini' $packagePilot }
  $bioText = Set-BioRender (Read-Ini $bio) $renderW $renderH
  Add-Change 'bio3.ini' '' '' 0 ($latin.GetBytes($bioText))
  Say "3DD $version ($($renderW)x$renderH)"
  foreach ($e in $final.Values) {
    if ($e.Path -eq 'pilot.ini') { continue }
    if ($e.Path -eq '3DD-Voice\speakers.ini' -and [IO.File]::Exists("$GamePath\$($e.Path)")) {
      Assert-RegularPath "$GamePath\$($e.Path)"
      if (-not $old.ContainsKey($e.Path) -or (Get-Digest "$GamePath\$($e.Path)") -ne $old[$e.Path].Hash) { continue }
    }
    Add-Change $e.Path "$root\files\$($e.Path)" $e.Hash $e.Size
  }
  foreach ($e in $old.Values) {
    if ($final.ContainsKey($e.Path)) { continue }
    $p = "$GamePath\$($e.Path)"
    Assert-RegularPath $p
    if ([IO.File]::Exists($p) -and (Get-Digest $p) -eq $e.Hash) { Add-Change $e.Path '' '-' 0 }
  }
  Add-Metadata $tools $root
}

try {
  Say ('Resident Evil 3DD Mod 1.60 — ' + $(if ($delta) { L 'update from 1.50' 'обновление с 1.50' } else { L 'complete package' 'полная сборка' })) Cyan
  $GamePath = Select-GameFolder $GamePath
  if (-not $GamePath) { throw 'No game folder' }
  Say $GamePath
  $parent = [IO.Path]::GetDirectoryName($GamePath)
  foreach ($n in 'RE3_MERCE.exe','ddraw.dll') { Assert-Required "$GamePath\$n" }
  $main=Get-Digest "$GamePath\ResidentEvil3.exe"; $merc=Get-Digest "$GamePath\RE3_MERCE.exe"
  $edition=$null
  foreach ($b in $builds.Keys) {
    if ($main -eq $builds[$b][0] -and $merc -eq $builds[$b][1]) { $edition=$b }
  }
  if (-not $edition -or (Get-Digest "$GamePath\ddraw.dll") -ne $ddrawHash) {
    throw (L 'Check ResidentEvil3.exe, RE3_MERCE.exe and ddraw.dll. Use GOG 1.0 hotfix4 in English, or Steam in English (4249120_Biohazard3\english).' 'Проверьте ResidentEvil3.exe, RE3_MERCE.exe и ddraw.dll. Требуется английская версия GOG 1.0 hotfix4 или Steam (4249120_Biohazard3\english).')
  }
  if ($edition -eq 'Steam') {
    Say (L 'Steam. Select English in the launcher.' 'Steam. Выберите English в лаунчере.')
  } else { Say 'GOG 1.0 hotfix4' }
  if ([IO.File]::Exists("$GamePath\HD-Remaster\installed-files.sha256")) {
    throw (L 'Please uninstall the earlier build first via HD-Remaster\Uninstall.cmd.' 'Сначала удалите прежнюю сборку через HD-Remaster\Uninstall.cmd.')
  }
  Assert-GameClosed
  $modDir = "$GamePath\3DD-Mod"
  $installed = "$modDir\installed-files.sha256"
  $pending = "$modDir\pending-160"
  $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
  $plan = [Collections.Generic.List[object]]::new()
  Assert-RegularPath $pending
  $newModDir = -not [IO.Directory]::Exists($modDir)
  if ($delta -and $newModDir) { throw (L 'Install the complete 3DD 1.60 package in this game first.' 'В этой папке нужна полная сборка 3DD 1.60.') }
  $prompt = if ($delta) { L 'Update this copy of 3DD 1.50 and keep your settings?' 'Обновить эту копию 3DD 1.50 с сохранением настроек?' }
    else { L 'Install 3DD here?' 'Установить 3DD в эту папку?' }
  if (-not (Confirm-Step $prompt)) { Finish 0 }
  # Acquire a write probe with no residue. A lock is shared by both installation modes.
  try {
    [void][IO.Directory]::CreateDirectory($modDir)
    $lock = [IO.FileStream]::new("$modDir\setup-160.lock",[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None,1024,[IO.FileOptions]::DeleteOnClose)
  } catch {
    if ([IO.File]::Exists("$modDir\setup-160.lock")) { throw (L 'Another installation is running.' 'Уже запущен другой установщик.') }
    $admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if ($Quiet -or $admin) { throw }
    Say (L 'Windows needs administrator permission to write to this folder.' 'Для записи в папку Windows запросит права администратора.') Yellow
    $argsUac = @('-NoProfile','-ExecutionPolicy','Bypass','-File',('"' + $PSCommandPath + '"'),'-GamePath',('"' + $GamePath + '"'))
    if ($delta) { $argsUac += '-Update' }
    $child=Start-Process powershell.exe -Verb RunAs -ArgumentList $argsUac -Wait -PassThru
    exit $child.ExitCode
  }
  Restore-Transaction
  # An interrupted full install can leave bio3.ini in pending-160 until the step above.
  Assert-Required "$GamePath\bio3.ini"
  Say (L 'Checking the installed version...' 'Проверяем установленную версию…')
  if ($delta) { Add-UpdateFiles } else { Add-FullFiles }
  Invoke-Transaction
  Say (L '3DD 1.60 is ready. Start the game as usual. F5 opens the 3DD menu.' '3DD 1.60 готова. Запустите игру как обычно. F5 открывает меню 3DD.') Green
  Say ((L 'Uninstall with ' 'Для удаления мода используйте ') + "$modDir\Uninstall.cmd")
  Finish 0
} catch {
  if ($lock) { $lock.Dispose() }
  Say ($_.Exception.Message) Red
  if ($newModDir -and [IO.Directory]::Exists($modDir) -and -not [IO.Directory]::GetFileSystemEntries($modDir).Length) { [IO.Directory]::Delete($modDir) }
  Finish 1
}
