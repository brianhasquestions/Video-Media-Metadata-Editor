# Builds vmeta (strict, warnings as errors), generates fixtures, and runs the functional,
# cross-validation (ffprobe/ffmpeg when available), and mutation-fuzz suites.
# Usage: .\run_tests.ps1 [-NoBuild] [-FuzzIterations 150] [-SkipFfmpeg] [-Filter <substring>]
# Exit code: 0 when every test passed, 1 otherwise.
param(
    [switch]$NoBuild,
    [int]$FuzzIterations = 150,
    [switch]$SkipFfmpeg,
    [string]$Filter = ''
)

$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$vmeta = Join-Path $root 'build\vmeta.exe'
$work = Join-Path $root 'build\tests'
$fixtures = Join-Path $work 'fixtures'
$script:passed = 0
$script:failed = 0
$script:failures = @()

function Write-Result([string]$name, [bool]$ok, [string]$detail) {
    if ($ok) { $script:passed++; Write-Host ("  PASS  {0}" -f $name) -ForegroundColor Green }
    else { $script:failed++; $script:failures += ("{0}: {1}" -f $name, $detail); Write-Host ("  FAIL  {0}`n        {1}" -f $name, $detail) -ForegroundColor Red }
}
function Test-Case([string]$name, [scriptblock]$body) {
    if ($Filter -and ($name -notlike "*$Filter*")) { return }
    try {
        $detail = & $body
        if ($null -eq $detail) { Write-Result $name $true '' } else { Write-Result $name $false ([string]$detail) }
    } catch {
        Write-Result $name $false ("exception: " + $_.Exception.Message)
    }
}
function Invoke-Vmeta {
    param([string[]]$Arguments)
    $psi = New-Object Diagnostics.ProcessStartInfo
    $psi.FileName = $vmeta
    $psi.Arguments = ($Arguments | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ } }) -join ' '
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = [Text.Encoding]::UTF8
    $psi.CreateNoWindow = $true
    $proc = [Diagnostics.Process]::Start($psi)
    $out = $proc.StandardOutput.ReadToEnd()
    if (-not $proc.WaitForExit(30000)) { $proc.Kill(); return @{ Code = -999; Out = $out; TimedOut = $true } }
    return @{ Code = $proc.ExitCode; Out = $out; TimedOut = $false }
}
function Get-Tags([string]$path) {
    $r = Invoke-Vmeta @($path, '--json')
    if ($r.Code -ne 0) { throw "vmeta --json failed ($($r.Code)): $($r.Out)" }
    $obj = $r.Out | ConvertFrom-Json
    return $obj[0]
}
function Copy-Fixture([string]$name, [string]$suffix) {
    $dst = Join-Path $work ("{0}_{1}{2}" -f [IO.Path]::GetFileNameWithoutExtension($name), $suffix, [IO.Path]::GetExtension($name))
    Copy-Item (Join-Path $fixtures $name) $dst -Force
    return $dst
}
function Expect([bool]$condition, [string]$message) { if (-not $condition) { throw $message } }
function Expect-Eq($actual, $expected, [string]$what) { if ("$actual" -ne "$expected") { throw ("{0}: expected [{1}] got [{2}]" -f $what, $expected, $actual) } }
function Same-Bytes([string]$a, [string]$b) {
    $x = [IO.File]::ReadAllBytes($a); $y = [IO.File]::ReadAllBytes($b)
    if ($x.Length -ne $y.Length) { return $false }
    for ($i = 0; $i -lt $x.Length; $i++) { if ($x[$i] -ne $y[$i]) { return $false } }
    return $true
}

# ---------- build + fixtures ----------
if (-not $NoBuild) {
    Write-Host "Building (strict)..."
    $build = Start-Process -FilePath 'cmd.exe' -ArgumentList '/c', ('"' + (Join-Path $root 'scripts\build.bat') + '" /strict') -NoNewWindow -Wait -PassThru
    if ($build.ExitCode -ne 0) { Write-Host "Build failed." -ForegroundColor Red; exit 1 }
}
if (-not (Test-Path $vmeta)) { Write-Host "vmeta.exe not found; build first." -ForegroundColor Red; exit 1 }
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
New-Item -ItemType Directory -Path $fixtures | Out-Null
& (Join-Path $root 'tests\gen_tests.ps1') -OutDir $fixtures | Out-Null

$ffprobe = $null; $ffmpeg = $null
if (-not $SkipFfmpeg) {
    $ffprobe = (Get-Command ffprobe -ErrorAction SilentlyContinue).Source
    $ffmpeg = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source
}
function Invoke-Native {
    param([string]$Exe, [string[]]$Arguments)
    $psi = New-Object Diagnostics.ProcessStartInfo
    $psi.FileName = $Exe
    $psi.Arguments = ($Arguments | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ } }) -join ' '
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = [Text.Encoding]::UTF8
    $psi.StandardErrorEncoding = [Text.Encoding]::UTF8
    $psi.CreateNoWindow = $true
    $proc = [Diagnostics.Process]::Start($psi)
    $errTask = $proc.StandardError.ReadToEndAsync()
    $out = $proc.StandardOutput.ReadToEnd()
    $proc.WaitForExit()
    return @{ Code = $proc.ExitCode; Out = $out; Err = $errTask.Result }
}
function Get-FfprobeTags([string]$path) {
    $r = Invoke-Native $ffprobe @('-v', 'error', '-show_entries', 'format_tags', '-of', 'json', $path)
    if ($r.Code -ne 0) { throw "ffprobe failed ($($r.Code)): $($r.Err)" }
    $obj = $r.Out | ConvertFrom-Json
    $tags = @{}
    if ($obj.format -and $obj.format.tags) { foreach ($p in $obj.format.tags.PSObject.Properties) { $tags[$p.Name.ToLowerInvariant()] = $p.Value } }
    return $tags
}

Write-Host "`n== Coding standard =="
Test-Case 'sources pass scripts\check_style.ps1' {
    $r = Invoke-Native 'powershell.exe' @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $root 'scripts\check_style.ps1'))
    if ($r.Code -ne 0) { return $r.Out }
}

Write-Host "`n== CLI basics =="
Test-Case 'help exits 0' { $r = Invoke-Vmeta @('--help'); if ($r.Code -ne 0 -or $r.Out -notmatch 'Usage') { "code $($r.Code)" } }
Test-Case 'no arguments exits 2' { $r = Invoke-Vmeta @(); if ($r.Code -ne 2) { "code $($r.Code)" } }
Test-Case '--keys lists every key with containers' { $r = Invoke-Vmeta @('--keys'); if ($r.Code -ne 0 -or $r.Out -notmatch 'cover\s+image\s+mp4\s+flac' -or $r.Out -notmatch 'engineer\s+text\s+avi\s+wave') { "code $($r.Code): $($r.Out)" } }
Test-Case 'unknown option exits 2' { $r = Invoke-Vmeta @((Join-Path $fixtures 'test.mp4'), '--bogus'); if ($r.Code -ne 2) { "code $($r.Code)" } }
Test-Case 'unknown key exits 2' { $r = Invoke-Vmeta @((Join-Path $fixtures 'test.mp4'), '--set', 'nokey=x'); if ($r.Code -ne 2 -or $r.Out -notmatch 'unknown key') { "code $($r.Code)" } }
Test-Case 'missing file exits 1' { $r = Invoke-Vmeta @((Join-Path $fixtures 'missing.mp4')); if ($r.Code -ne 1) { "code $($r.Code)" } }
Test-Case 'non-media file is refused with a reason' { $r = Invoke-Vmeta @((Join-Path $fixtures 'notmedia.txt')); if ($r.Code -ne 1 -or $r.Out -notmatch 'unrecognized container') { "code $($r.Code): $($r.Out)" } }
Test-Case 'FLV is named as unsupported' { $r = Invoke-Vmeta @((Join-Path $fixtures 'fake.flv')); if ($r.Code -ne 1 -or $r.Out -notmatch 'FLV') { "code $($r.Code): $($r.Out)" } }
Test-Case 'dry-run without edits exits 2' { $r = Invoke-Vmeta @((Join-Path $fixtures 'test.mp4'), '--dry-run'); if ($r.Code -ne 2) { "code $($r.Code)" } }
Test-Case 'wildcard expands to several files in JSON' {
    $r = Invoke-Vmeta @((Join-Path $fixtures 'test*.mp4'), '--json')
    if ($r.Code -ne 0) { return "code $($r.Code): $($r.Out)" }
    $arr = $r.Out | ConvertFrom-Json
    if ($arr.Count -lt 5) { return "only $($arr.Count) entries" }
    foreach ($e in $arr) { if ($e.format -ne 'mp4') { return "bad format $($e.format) for $($e.file)" } }
}
Test-Case 'multiple files, one bad, exits 1 but reports both' {
    $r = Invoke-Vmeta @((Join-Path $fixtures 'test.avi'), (Join-Path $fixtures 'notmedia.txt'), '--summary')
    if ($r.Code -ne 1 -or $r.Out -notmatch 'AVI \(RIFF\)' -or $r.Out -notmatch 'unrecognized') { "code $($r.Code): $($r.Out)" }
}
Test-Case 'JSON escapes quotes and backslashes in paths/values' {
    $f = Copy-Fixture 'test.mp4' 'json'
    $r = Invoke-Vmeta @($f, '--set', 'comment=say "hi" \ back')
    if ($r.Code -ne 0) { return "set failed: $($r.Out)" }
    $t = Get-Tags $f
    Expect-Eq $t.tags.comment 'say "hi" \ back' 'comment'
}

Write-Host "`n== Format detection and views =="
foreach ($pair in @(@('test.mp4', 'MP4/MOV'), @('test.avi', 'AVI'), @('test.mkv', 'Matroska'), @('test.wav', 'WAVE'), @('test.flac', 'FLAC'), @('test_id3.flac', 'FLAC'))) {
    $file = $pair[0]; $expect = $pair[1]
    Test-Case "view $file reports $expect and a tree" {
        $r = Invoke-Vmeta @((Join-Path $fixtures $file))
        if ($r.Code -ne 0) { return "code $($r.Code): $($r.Out)" }
        if ($r.Out -notmatch [regex]::Escape($expect)) { return "format missing: $($r.Out)" }
        if ($r.Out -notmatch 'Metadata values') { return "summary missing" }
    }
}
Test-Case 'MP4 view decodes 3GP and ilst values' {
    $r = Invoke-Vmeta @((Join-Path $fixtures 'test.mp4'))
    if ($r.Out -notmatch '3GP Style Title' -or $r.Out -notmatch 'Old Title' -or $r.Out -notmatch '3 of 12') { $r.Out }
}
Test-Case 'MP4 QuickTime udta atom is decoded and read as title' {
    $t = Get-Tags (Join-Path $fixtures 'test_qt.mp4')
    Expect-Eq $t.tags.title 'QuickTime Title' 'title'
}
Test-Case 'MP4 moov/meta/ilst (no udta) is read' { $t = Get-Tags (Join-Path $fixtures 'test_topmeta.mp4'); Expect-Eq $t.tags.title 'Top Meta Title' 'title' }
Test-Case 'MP4 3GP titl is not preferred over ilst title' { $t = Get-Tags (Join-Path $fixtures 'test.mp4'); Expect-Eq $t.tags.title 'Old Title' 'title'; Expect-Eq $t.tags.track '3/12' 'track'; Expect-Eq $t.tags.artist 'Old Artist' 'artist' }
Test-Case 'MKV reads title, global tags, not track tags' {
    $t = Get-Tags (Join-Path $fixtures 'test_indexed.mkv')
    Expect-Eq $t.tags.title 'Indexed Title' 'title'; Expect-Eq $t.tags.artist 'Old Artist' 'artist'; Expect-Eq $t.tags.comment 'Old Comment' 'comment'
    Expect ($null -eq $t.tags.PSObject.Properties['bps']) 'track-level BPS leaked into summary'
}
Test-Case 'WAVE reads INFO' { $t = Get-Tags (Join-Path $fixtures 'test.wav'); Expect-Eq $t.tags.title 'Old WAV Title' 'title'; Expect-Eq $t.tags.artist 'Old WAV Artist' 'artist' }
Test-Case 'FLAC reads comments and combines track/total' { $t = Get-Tags (Join-Path $fixtures 'test.flac'); Expect-Eq $t.tags.title 'Old FLAC Title' 'title'; Expect-Eq $t.tags.track '2/9' 'track'; Expect-Eq $t.tags.album 'Old Album' 'album' }
Test-Case 'FLAC with leading ID3v2 is detected' { $t = Get-Tags (Join-Path $fixtures 'test_id3.flac'); Expect-Eq $t.format 'flac' 'format'; Expect-Eq $t.tags.title 'Old FLAC Title' 'title' }
Test-Case 'MKV view lists Tags element' { $r = Invoke-Vmeta @((Join-Path $fixtures 'test_indexed.mkv')); if ($r.Out -notmatch '\[Tags\]' -or $r.Out -notmatch 'SimpleTag') { $r.Out } }

Write-Host "`n== Editing round trips =="
$unicode = 'Título — 日本語 ✓'
$editCases = @(
    @{ File = 'test.mp4'; Keys = @('title', 'artist', 'album', 'year', 'comment', 'genre', 'encoder', 'description', 'copyright', 'keywords', 'lyrics', 'composer', 'albumartist') },
    @{ File = 'test_notags.mp4'; Keys = @('title', 'artist') },
    @{ File = 'test_topmeta.mp4'; Keys = @('title', 'genre') },
    @{ File = 'test_qt.mp4'; Keys = @('title', 'comment') },
    @{ File = 'test_moovlast.mp4'; Keys = @('title', 'description') },
    @{ File = 'test_free.mp4'; Keys = @('title', 'comment') },
    @{ File = 'test.avi'; Keys = @('title', 'artist', 'album', 'year', 'comment', 'genre', 'encoder', 'description', 'copyright', 'keywords', 'engineer', 'source', 'technician', 'language') },
    @{ File = 'test_noinfo.avi'; Keys = @('title') },
    @{ File = 'test.wav'; Keys = @('title', 'artist', 'comment', 'engineer') },
    @{ File = 'test_noinfo.wav'; Keys = @('title', 'genre') },
    @{ File = 'test_indexed.mkv'; Keys = @('title', 'artist', 'album', 'year', 'comment', 'genre', 'encoder', 'description', 'copyright', 'keywords', 'lyrics', 'composer', 'albumartist') },
    @{ File = 'test_indexed_tight.mkv'; Keys = @('artist', 'comment', 'genre') },
    @{ File = 'test_indexed_notags.mkv'; Keys = @('title', 'artist', 'description') },
    @{ File = 'test.flac'; Keys = @('title', 'artist', 'album', 'year', 'comment', 'genre', 'encoder', 'description', 'copyright', 'keywords', 'lyrics', 'composer', 'albumartist', 'language') },
    @{ File = 'test_tight.flac'; Keys = @('title', 'comment') },
    @{ File = 'test_nocomment.flac'; Keys = @('title', 'artist') },
    @{ File = 'test_id3.flac'; Keys = @('title') }
)
foreach ($case in $editCases) {
    $file = $case.File; $keys = $case.Keys
    Test-Case "set+readback all text keys on $file" {
        $f = Copy-Fixture $file 'set'
        $args = @($f)
        foreach ($k in $keys) { $args += @('--set', ("{0}={1} value {2}" -f $k, $k, $unicode)) }
        $r = Invoke-Vmeta $args
        if ($r.Code -ne 0) { return "set failed ($($r.Code)): $($r.Out)" }
        $t = Get-Tags $f
        foreach ($k in $keys) { Expect-Eq $t.tags.$k ("{0} value {1}" -f $k, $unicode) $k }
        $r2 = Invoke-Vmeta @($f)
        if ($r2.Code -ne 0) { return "view after edit failed: $($r2.Out)" }
    }
    Test-Case "second edit (grow) and remove on $file" {
        $f = Copy-Fixture $file 'grow'
        $long = 'L' * 3000
        $r = Invoke-Vmeta @($f, '--set', "$($keys[0])=$long")
        if ($r.Code -ne 0) { return "grow failed: $($r.Out)" }
        $t = Get-Tags $f
        Expect-Eq $t.tags.($keys[0]) $long 'long value'
        $r = Invoke-Vmeta @($f, '--set', "$($keys[0])=short again")
        if ($r.Code -ne 0) { return "shrink failed: $($r.Out)" }
        $t = Get-Tags $f
        Expect-Eq $t.tags.($keys[0]) 'short again' 'shrunk value'
        $r = Invoke-Vmeta @($f, '--remove', $keys[0])
        if ($r.Code -ne 0) { return "remove failed: $($r.Out)" }
        $t = Get-Tags $f
        Expect ($null -eq $t.tags.PSObject.Properties[$keys[0]]) "key still present after remove: $($t.tags | ConvertTo-Json -Compress)"
        $r = Invoke-Vmeta @($f, '--remove', $keys[0])
        if ($r.Code -ne 0) { return "second remove (absent key) failed: $($r.Out)" }
    }
    Test-Case "dry-run leaves $file untouched" {
        $f = Copy-Fixture $file 'dry'
        $orig = Join-Path $fixtures $file
        $r = Invoke-Vmeta @($f, '--set', "$($keys[0])=dry value", '--dry-run')
        if ($r.Code -ne 0 -or $r.Out -notmatch 'Dry run') { return "code $($r.Code): $($r.Out)" }
        if (-not (Same-Bytes $f $orig)) { return "file changed by dry run" }
    }
    Test-Case "backup keeps original for $file" {
        $f = Copy-Fixture $file 'bak'
        $orig = Join-Path $fixtures $file
        $r = Invoke-Vmeta @($f, '--set', "$($keys[0])=backup value", '--backup')
        if ($r.Code -ne 0) { return "code $($r.Code): $($r.Out)" }
        if (-not (Test-Path "$f.bak")) { return "no .bak created" }
        if (-not (Same-Bytes "$f.bak" $orig)) { return ".bak differs from original" }
        $t = Get-Tags $f
        Expect-Eq $t.tags.($keys[0]) 'backup value' 'value'
    }
}

Write-Host "`n== Format-specific behaviour =="
Test-Case 'MP4 moov-last edit is applied in place' {
    $f = Copy-Fixture 'test_moovlast.mp4' 'inplace'
    $r = Invoke-Vmeta @($f, '--set', 'title=In place title')
    if ($r.Code -ne 0 -or $r.Out -notmatch 'in place') { return "code $($r.Code): $($r.Out)" }
}
Test-Case 'MP4 free-box absorption edits in place, then a huge value forces a rewrite with padding' {
    $f = Copy-Fixture 'test_free.mp4' 'absorb'
    $r = Invoke-Vmeta @($f, '--set', 'title=fits in free space')
    if ($r.Code -ne 0 -or $r.Out -notmatch 'in place') { return "first: code $($r.Code): $($r.Out)" }
    $r = Invoke-Vmeta @($f, '--set', ('comment=' + ('X' * 2000)))
    if ($r.Code -ne 0 -or $r.Out -notmatch 'rewritten') { return "second: code $($r.Code): $($r.Out)" }
    $r = Invoke-Vmeta @($f, '--set', 'genre=after rewrite')
    if ($r.Code -ne 0 -or $r.Out -notmatch 'in place') { return "third (should use reserved padding): code $($r.Code): $($r.Out)" }
    $t = Get-Tags $f
    Expect-Eq $t.tags.title 'fits in free space' 'title'; Expect-Eq $t.tags.genre 'after rewrite' 'genre'
    $view = Invoke-Vmeta @($f)
    if ($view.Out -notmatch '\[mdat\]') { return "mdat lost" }
}
Test-Case 'MP4 stco offsets follow moov growth (mdat offset in tree matches stco)' {
    $f = Copy-Fixture 'test.mp4' 'stco'
    $r = Invoke-Vmeta @($f, '--set', ('description=' + ('D' * 1500)))
    if ($r.Code -ne 0) { return $r.Out }
    $bytes = [IO.File]::ReadAllBytes($f)
    $idx = -1
    for ($i = 0; $i -lt $bytes.Length - 4; $i++) { if ($bytes[$i] -eq 0x6D -and $bytes[$i+1] -eq 0x64 -and $bytes[$i+2] -eq 0x61 -and $bytes[$i+3] -eq 0x74) { $idx = $i; break } }
    if ($idx -lt 0) { return "mdat not found" }
    $mdatData = $idx + 4
    $s = -1
    for ($i = 0; $i -lt $bytes.Length - 4; $i++) { if ($bytes[$i] -eq 0x73 -and $bytes[$i+1] -eq 0x74 -and $bytes[$i+2] -eq 0x63 -and $bytes[$i+3] -eq 0x6F) { $s = $i; break } }
    $entry = ([uint32]$bytes[$s+12] -shl 24) -bor ([uint32]$bytes[$s+13] -shl 16) -bor ([uint32]$bytes[$s+14] -shl 8) -bor [uint32]$bytes[$s+15]
    if ($entry -ne $mdatData) { return "stco=$entry mdat payload=$mdatData" }
}
Test-Case 'MP4 editing the title removes the 3GP/QuickTime duplicates' {
    $f = Copy-Fixture 'test.mp4' 'dedupe'
    $r = Invoke-Vmeta @($f, '--set', 'title=Only Title')
    if ($r.Code -ne 0) { return $r.Out }
    $view = Invoke-Vmeta @($f)
    if ($view.Out -match '\[titl\]') { return "3GP titl still present" }
    $f2 = Copy-Fixture 'test_qt.mp4' 'dedupe'
    $r = Invoke-Vmeta @($f2, '--set', 'title=Only Title')
    if ($r.Code -ne 0) { return $r.Out }
    $view = Invoke-Vmeta @($f2)
    if (([regex]::Matches($view.Out, 'title')).Count -lt 1) { return "no title" }
    $t = Get-Tags $f2
    Expect-Eq $t.tags.title 'Only Title' 'title'
    if ($view.Out -match 'QuickTime text atom') { return "QuickTime atom still present" }
}
Test-Case 'MP4 track/disc pairs and validation' {
    $f = Copy-Fixture 'test.mp4' 'pairs'
    $r = Invoke-Vmeta @($f, '--set', 'track=7/20', '--set', 'disc=2')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect-Eq $t.tags.track '7/20' 'track'; Expect-Eq $t.tags.disc '2' 'disc'
    $r = Invoke-Vmeta @($f, '--set', 'track=abc')
    if ($r.Code -ne 1 -or $r.Out -notmatch 'number') { return "bad pair accepted: $($r.Out)" }
    $r = Invoke-Vmeta @($f, '--set', 'track=70000')
    if ($r.Code -ne 1) { return "overflow pair accepted" }
}
Test-Case 'MP4 cover art set (PNG then JPEG) and remove' {
    $f = Copy-Fixture 'test.mp4' 'cover'
    $r = Invoke-Vmeta @($f, '--set', ('cover=' + (Join-Path $fixtures 'cover.png')))
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    if ($t.tags.cover -notmatch 'PNG image') { return "cover: $($t.tags.cover)" }
    $r = Invoke-Vmeta @($f, '--set', ('cover=' + (Join-Path $fixtures 'cover.jpg')))
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    if ($t.tags.cover -notmatch 'JPEG image') { return "cover: $($t.tags.cover)" }
    $view = Invoke-Vmeta @($f)
    if (([regex]::Matches($view.Out, '\[covr\]')).Count -ne 1) { return "expected exactly one covr" }
    $r = Invoke-Vmeta @($f, '--remove', 'cover')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect ($null -eq $t.tags.PSObject.Properties['cover']) 'cover still present'
    $r = Invoke-Vmeta @($f, '--set', ('cover=' + (Join-Path $fixtures 'notmedia.txt')))
    if ($r.Code -ne 1 -or $r.Out -notmatch 'JPEG or PNG') { return "non-image accepted: $($r.Out)" }
    $r = Invoke-Vmeta @($f, '--set', 'cover=C:\does\not\exist.png')
    if ($r.Code -ne 1) { return "missing image accepted" }
}
Test-Case 'unsupported key for a container is refused (cover on AVI, disc on MKV)' {
    $f = Copy-Fixture 'test.avi' 'unsup'
    $r = Invoke-Vmeta @($f, '--set', 'cover=x.png')
    if ($r.Code -ne 1 -or $r.Out -notmatch 'not supported for AVI') { return "code $($r.Code): $($r.Out)" }
    $f = Copy-Fixture 'test_indexed.mkv' 'unsup'
    $r = Invoke-Vmeta @($f, '--set', 'disc=1')
    if ($r.Code -ne 1 -or $r.Out -notmatch 'not supported') { return "code $($r.Code): $($r.Out)" }
    if (-not (Same-Bytes $f (Join-Path $fixtures 'test_indexed.mkv'))) { return "file modified despite refusal" }
}
Test-Case 'AVI INFO is written as UTF-8 and old list becomes JUNK' {
    $f = Copy-Fixture 'test.avi' 'utf8'
    $r = Invoke-Vmeta @($f, '--set', 'title=Ünïcödé Tïtle')
    if ($r.Code -ne 0) { return $r.Out }
    $bytes = [IO.File]::ReadAllBytes($f)
    $text = [Text.Encoding]::UTF8.GetString($bytes)
    if ($text -notmatch 'Ünïcödé Tïtle') { return "UTF-8 bytes not found" }
    $view = Invoke-Vmeta @($f)
    if ($view.Out -notmatch '\[JUNK\]') { return "old INFO not junked" }
    if (([regex]::Matches($view.Out, '\[LIST:INFO\]')).Count -ne 1) { return "expected one INFO list" }
}
Test-Case 'AVI ANSI legacy INFO values still decode' {
    $f = Copy-Fixture 'test.avi' 'ansi'
    $bytes = [IO.File]::ReadAllBytes($f)
    $idx = [Text.Encoding]::ASCII.GetString($bytes).IndexOf('Old AVI Title')
    $bytes[$idx] = 0xC9
    [IO.File]::WriteAllBytes($f, $bytes)
    $t = Get-Tags $f
    if ($t.tags.title.Length -lt 5) { return "title: $($t.tags.title)" }
    if ($t.tags.title -match [char]0xFFFD) { return "replacement char in title" }
}
Test-Case 'MKV without SeekHead: title edits fit in place, shrink pads with Void, overflow is refused' {
    $f = Copy-Fixture 'test.mkv' 'inplace'
    $r = Invoke-Vmeta @($f, '--set', "title=In place $unicode")
    if ($r.Code -ne 0 -or $r.Out -notmatch 'in SegmentInfo') { return "set: code $($r.Code): $($r.Out)" }
    $t = Get-Tags $f
    Expect-Eq $t.tags.title "In place $unicode" 'title'
    $r = Invoke-Vmeta @($f, '--set', 'title=x')
    if ($r.Code -ne 0) { return "shrink: $($r.Out)" }
    $t = Get-Tags $f
    Expect-Eq $t.tags.title 'x' 'shrunk title'
    $view = Invoke-Vmeta @($f)
    if ($view.Out -notmatch '\[Void\]') { return "no Void padding after shrink" }
    $r = Invoke-Vmeta @($f, '--remove', 'title')
    if ($r.Code -ne 0) { return "remove: $($r.Out)" }
    $t = Get-Tags $f
    Expect ($null -eq $t.tags.PSObject.Properties['title']) 'title still present'
    $r = Invoke-Vmeta @($f, '--set', ('title=' + ('T' * 500)))
    if ($r.Code -ne 1 -or $r.Out -notmatch 'SeekHead') { return "overflow: code $($r.Code): $($r.Out)" }
}
Test-Case 'MKV tags edit on a file without SeekHead fails cleanly and leaves the file intact' {
    $f = Copy-Fixture 'test.mkv' 'noseek'
    $r = Invoke-Vmeta @($f, '--set', 'artist=Nope')
    if ($r.Code -ne 1 -or $r.Out -notmatch 'SeekHead') { return "code $($r.Code): $($r.Out)" }
    if (-not (Same-Bytes $f (Join-Path $fixtures 'test.mkv'))) { return "file modified despite failure" }
}
Test-Case 'MKV tight Tags relocates and later edit reuses it' {
    $f = Copy-Fixture 'test_indexed_tight.mkv' 'reloc'
    $r = Invoke-Vmeta @($f, '--set', ('comment=' + ('R' * 500)))
    if ($r.Code -ne 0 -or $r.Out -notmatch 'relocated') { return "code $($r.Code): $($r.Out)" }
    $t = Get-Tags $f
    Expect-Eq $t.tags.comment ('R' * 500) 'comment'; Expect-Eq $t.tags.artist 'Old Artist' 'artist kept'
    $view = Invoke-Vmeta @($f)
    if ($view.Out -notmatch 'BPS') { return "track-level tag lost" }
    $r = Invoke-Vmeta @($f, '--set', 'genre=Test')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect-Eq $t.tags.genre 'Test' 'genre'; Expect-Eq $t.tags.comment ('R' * 500) 'comment kept'
}
Test-Case 'MKV title growth relocates SegmentInfo and SeekHead follows' {
    $f = Copy-Fixture 'test_indexed.mkv' 'titlegrow'
    $r = Invoke-Vmeta @($f, '--set', ('title=' + ('T' * 800)))
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect-Eq $t.tags.title ('T' * 800) 'title'; Expect-Eq $t.tags.artist 'Old Artist' 'artist'
    $r = Invoke-Vmeta @($f, '--set', 'artist=After', '--set', 'title=Short')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect-Eq $t.tags.title 'Short' 'title'; Expect-Eq $t.tags.artist 'After' 'artist'
}
Test-Case 'MKV removing every global tag voids Tags' {
    $f = Copy-Fixture 'test_indexed.mkv' 'voidtags'
    $r = Invoke-Vmeta @($f, '--remove', 'artist', '--remove', 'comment')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect ($null -eq $t.tags.PSObject.Properties['artist']) 'artist remains'
    $view = Invoke-Vmeta @($f)
    if ($view.Out -notmatch 'BPS') { return "track tag should survive (non-global Tag kept)" }
}
Test-Case 'FLAC cover set/remove and pair fields' {
    $f = Copy-Fixture 'test.flac' 'cover'
    $r = Invoke-Vmeta @($f, '--set', ('cover=' + (Join-Path $fixtures 'cover.jpg')), '--set', 'track=4/10', '--set', 'disc=1/2')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    if ($t.tags.cover -notmatch 'image/jpeg') { return "cover: $($t.tags.cover)" }
    Expect-Eq $t.tags.track '4/10' 'track'; Expect-Eq $t.tags.disc '1/2' 'disc'
    $view = Invoke-Vmeta @($f)
    if ($view.Out -notmatch 'TRACKTOTAL=10' -or $view.Out -notmatch 'DISCNUMBER=1' -or $view.Out -notmatch '4 x 3') { return $view.Out }
    $r = Invoke-Vmeta @($f, '--set', ('cover=' + (Join-Path $fixtures 'cover.png')))
    if ($r.Code -ne 0) { return $r.Out }
    $view = Invoke-Vmeta @($f)
    if (([regex]::Matches($view.Out, '\[PICTURE\]')).Count -ne 1) { return "expected one PICTURE" }
    $r = Invoke-Vmeta @($f, '--remove', 'cover', '--remove', 'track')
    if ($r.Code -ne 0) { return $r.Out }
    $t = Get-Tags $f
    Expect ($null -eq $t.tags.PSObject.Properties['cover']) 'cover remains'
    Expect ($null -eq $t.tags.PSObject.Properties['track']) 'track remains'
    $view = Invoke-Vmeta @($f)
    if ($view.Out -match 'TRACKTOTAL') { return "TRACKTOTAL survived track removal" }
}
Test-Case 'FLAC padding is reused after a rewrite' {
    $f = Copy-Fixture 'test_tight.flac' 'pad'
    $r = Invoke-Vmeta @($f, '--set', 'title=needs rewrite because tight')
    if ($r.Code -ne 0 -or $r.Out -notmatch 'rewritten') { return "code $($r.Code): $($r.Out)" }
    $r = Invoke-Vmeta @($f, '--set', 'title=now fits')
    if ($r.Code -ne 0 -or $r.Out -notmatch 'in place') { return "code $($r.Code): $($r.Out)" }
    $bytes = [IO.File]::ReadAllBytes($f)
    if ([Text.Encoding]::ASCII.GetString($bytes) -notmatch 'FAKEFLACFRAMES-0123456789') { return "frames damaged" }
}
Test-Case 'FLAC ID3-prefixed file keeps the ID3 tag after edit' {
    $f = Copy-Fixture 'test_id3.flac' 'keepid3'
    $r = Invoke-Vmeta @($f, '--set', ('title=' + ('Z' * 400)))
    if ($r.Code -ne 0) { return $r.Out }
    $bytes = [IO.File]::ReadAllBytes($f)
    if ($bytes[0] -ne 0x49 -or $bytes[1] -ne 0x44 -or $bytes[2] -ne 0x33) { return "ID3 prefix lost" }
    $t = Get-Tags $f
    Expect-Eq $t.tags.title ('Z' * 400) 'title'
}
Test-Case 'WAVE audio data survives edits byte for byte' {
    $f = Copy-Fixture 'test.wav' 'audio'
    $before = [IO.File]::ReadAllBytes($f)
    $r = Invoke-Vmeta @($f, '--set', 'title=New', '--set', 'comment=C')
    if ($r.Code -ne 0) { return $r.Out }
    $after = [IO.File]::ReadAllBytes($f)
    for ($i = 0; $i -lt 12 + 24 + 8 + 17640; $i++) { if ($i -ge 4 -and $i -lt 8) { continue }; if ($before[$i] -ne $after[$i]) { return "byte $i changed" } }
}
Test-Case 'read-only file edit fails cleanly' {
    $f = Copy-Fixture 'test.mkv' 'readonly'
    Set-ItemProperty $f -Name IsReadOnly -Value $true
    try {
        $r = Invoke-Vmeta @($f, '--set', 'title=x')
        if ($r.Code -ne 1 -or $r.Out -notmatch 'Error') { return "code $($r.Code): $($r.Out)" }
    } finally { Set-ItemProperty $f -Name IsReadOnly -Value $false }
}

if ($ffprobe) {
    Write-Host "`n== ffprobe cross-checks (synthetic fixtures) =="
    $probeCases = @(
        @{ File = 'test.mp4'; Set = @{ title = 'Probe MP4'; artist = 'Probe Artist'; comment = 'Cömment' }; Map = @{ title = 'title'; artist = 'artist'; comment = 'comment' } },
        @{ File = 'test_moovlast.mp4'; Set = @{ title = 'Probe Last' }; Map = @{ title = 'title' } },
        @{ File = 'test.avi'; Set = @{ title = 'Probe AVI'; artist = 'Ärtist'; genre = 'Rock' }; Map = @{ title = 'title'; artist = 'artist'; genre = 'genre' } },
        @{ File = 'test.wav'; Set = @{ title = 'Probe WAV'; comment = 'wave comment' }; Map = @{ title = 'title'; comment = 'comment' } },
        @{ File = 'test_indexed.mkv'; Set = @{ title = 'Probe MKV'; artist = 'MKV Artist'; genre = 'Jazz' }; Map = @{ title = 'title'; artist = 'artist'; genre = 'genre' } },
        @{ File = 'test.flac'; Set = @{ title = 'Probe FLAC'; artist = 'FLAC Artist'; album = 'Álbum' }; Map = @{ title = 'title'; artist = 'artist'; album = 'album' } }
    )
    foreach ($case in $probeCases) {
        $file = $case.File
        Test-Case "ffprobe reads back edits on $file" {
            $f = Copy-Fixture $file 'probe'
            $args = @($f)
            foreach ($k in $case.Set.Keys) { $args += @('--set', ("{0}={1}" -f $k, $case.Set[$k])) }
            $r = Invoke-Vmeta $args
            if ($r.Code -ne 0) { return "edit failed: $($r.Out)" }
            $tags = Get-FfprobeTags $f
            foreach ($k in $case.Map.Keys) { Expect-Eq $tags[$case.Map[$k]] $case.Set[$k] "ffprobe $($case.Map[$k])" }
        }
    }
}

if ($ffmpeg -and $ffprobe) {
    Write-Host "`n== ffmpeg-generated real media =="
    $real = Join-Path $work 'real'
    New-Item -ItemType Directory -Path $real | Out-Null
    $gen = @(
        @{ Name = 'real.mp4'; Args = @('-f', 'lavfi', '-i', 'testsrc=size=64x48:rate=10', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=22050', '-t', '1', '-c:v', 'mpeg4', '-c:a', 'aac', '-movflags', '+faststart') },
        @{ Name = 'real_moovlast.mp4'; Args = @('-f', 'lavfi', '-i', 'testsrc=size=64x48:rate=10', '-t', '1', '-c:v', 'mpeg4') },
        @{ Name = 'real.avi'; Args = @('-f', 'lavfi', '-i', 'testsrc=size=64x48:rate=10', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=22050', '-t', '1', '-c:v', 'mpeg4', '-c:a', 'pcm_s16le') },
        @{ Name = 'real.mkv'; Args = @('-f', 'lavfi', '-i', 'testsrc=size=64x48:rate=10', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=22050', '-t', '1', '-c:v', 'mpeg4', '-c:a', 'pcm_s16le', '-metadata', 'title=Real Title') },
        @{ Name = 'real.wav'; Args = @('-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=22050', '-t', '1', '-c:a', 'pcm_s16le') },
        @{ Name = 'real.flac'; Args = @('-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=22050', '-t', '1', '-c:a', 'flac') }
    )
    foreach ($g in $gen) {
        $out = Join-Path $real $g.Name
        $null = Invoke-Native $ffmpeg (@('-v', 'error', '-y') + $g.Args + @($out))
        if (-not (Test-Path $out)) { Write-Host "  (skipped $($g.Name): ffmpeg could not generate it)"; continue }
        $name = $g.Name
        Test-Case "real $name edits verify with ffprobe and decode fully" {
            $keys = @('title', 'artist', 'comment')
            $args = @($out)
            foreach ($k in $keys) { $args += @('--set', ("{0}=Real {1} {2}" -f $k, $k, $unicode)) }
            $r = Invoke-Vmeta $args
            if ($r.Code -ne 0) { return "edit failed: $($r.Out)" }
            $tags = Get-FfprobeTags $out
            foreach ($k in $keys) { Expect-Eq $tags[$k] ("Real {0} {1}" -f $k, $unicode) "ffprobe $k" }
            $long = 'P' * 5000
            $r = Invoke-Vmeta @($out, '--set', "title=$long")
            if ($r.Code -ne 0) { return "grow failed: $($r.Out)" }
            $tags = Get-FfprobeTags $out
            Expect-Eq $tags['title'] $long 'ffprobe long title'
            $decode = Invoke-Native $ffmpeg @('-v', 'error', '-i', $out, '-f', 'null', '-')
            if ($decode.Code -ne 0 -or $decode.Err.Trim().Length -gt 0) { return "decode errors: $($decode.Err)" }
            $r = Invoke-Vmeta @($out, '--remove', 'artist', '--set', 'title=Final')
            if ($r.Code -ne 0) { return "final edit failed: $($r.Out)" }
            $tags = Get-FfprobeTags $out
            Expect-Eq $tags['title'] 'Final' 'ffprobe final title'
            Expect ($null -eq $tags['artist']) 'artist still visible to ffprobe'
            $decode = Invoke-Native $ffmpeg @('-v', 'error', '-i', $out, '-f', 'null', '-')
            if ($decode.Code -ne 0 -or $decode.Err.Trim().Length -gt 0) { return "decode errors after final edit: $($decode.Err)" }
        }
    }
    Test-Case 'real MP4 cover art is visible to ffprobe as an attached picture' {
        $out = Join-Path $real 'real.mp4'
        if (-not (Test-Path $out)) { return $null }
        $r = Invoke-Vmeta @($out, '--set', ('cover=' + (Join-Path $fixtures 'cover.png')))
        if ($r.Code -ne 0) { return $r.Out }
        $probe = Invoke-Native $ffprobe @('-v', 'error', '-show_streams', '-of', 'json', $out)
        $streams = $probe.Out | ConvertFrom-Json
        $pic = $streams.streams | Where-Object { $_.disposition -and $_.disposition.attached_pic -eq 1 }
        if (-not $pic) { return "no attached_pic stream reported" }
    }
    Test-Case 'real FLAC cover art is visible to ffprobe as an attached picture' {
        $out = Join-Path $real 'real.flac'
        if (-not (Test-Path $out)) { return $null }
        $r = Invoke-Vmeta @($out, '--set', ('cover=' + (Join-Path $fixtures 'cover.jpg')), '--set', 'track=3/9')
        if ($r.Code -ne 0) { return $r.Out }
        $probe = Invoke-Native $ffprobe @('-v', 'error', '-show_streams', '-show_entries', 'format_tags', '-of', 'json', $out)
        $obj = $probe.Out | ConvertFrom-Json
        $pic = $obj.streams | Where-Object { $_.disposition -and $_.disposition.attached_pic -eq 1 }
        if (-not $pic) { return "no attached_pic stream reported" }
        if ($obj.format.tags.track -ne '3' -and $obj.format.tags.TRACKNUMBER -ne '3') { return "track not visible: $($obj.format.tags | ConvertTo-Json -Compress)" }
        $decode = Invoke-Native $ffmpeg @('-v', 'error', '-i', $out, '-f', 'null', '-')
        if ($decode.Code -ne 0 -or $decode.Err.Trim().Length -gt 0) { return "decode errors: $($decode.Err)" }
    }
    Test-Case 'real MKV: title only, tags relocation on an ffmpeg file, ffprobe agrees' {
        $out = Join-Path $real 'real.mkv'
        if (-not (Test-Path $out)) { return $null }
        $r = Invoke-Vmeta @($out, '--set', ('genre=' + ('G' * 3000)), '--set', 'album=Real Album')
        if ($r.Code -ne 0) { return $r.Out }
        $tags = Get-FfprobeTags $out
        Expect-Eq $tags['genre'] ('G' * 3000) 'ffprobe genre'; Expect-Eq $tags['album'] 'Real Album' 'ffprobe album'
        $decode = Invoke-Native $ffmpeg @('-v', 'error', '-i', $out, '-f', 'null', '-')
        if ($decode.Code -ne 0 -or $decode.Err.Trim().Length -gt 0) { return "decode errors: $($decode.Err)" }
    }
} elseif (-not $SkipFfmpeg) {
    Write-Host "`n(ffmpeg/ffprobe not found on PATH; cross-validation skipped)"
}

Write-Host "`n== GUI smoke test =="
Test-Case 'vmetagui starts with a file, shows it in the title, and closes cleanly' {
    $gui = Join-Path $root 'build\vmetagui.exe'
    if (-not (Test-Path $gui)) { return "vmetagui.exe missing" }
    $f = Copy-Fixture 'test_indexed.mkv' 'gui'
    $proc = Start-Process -FilePath $gui -ArgumentList ('"' + $f + '"') -PassThru
    Start-Sleep -Seconds 3
    if ($proc.HasExited) { return "exited early with code $($proc.ExitCode)" }
    $proc.Refresh()
    $title = $proc.MainWindowTitle
    $closed = $proc.CloseMainWindow()
    if (-not $proc.WaitForExit(5000)) { $proc.Kill(); return "did not close on WM_CLOSE (title: $title)" }
    if ($title -notmatch 'test_indexed_gui.mkv') { return "unexpected window title: $title" }
    if ($proc.ExitCode -ne 0) { return "exit code $($proc.ExitCode)" }
}

if ($FuzzIterations -gt 0) {
    Write-Host "`n== Mutation fuzz ($FuzzIterations iterations per fixture; checks for crashes and hangs) =="
    $rng = New-Object Random 12345
    $fuzzDir = Join-Path $work 'fuzz'
    New-Item -ItemType Directory -Path $fuzzDir | Out-Null
    $fuzzFixtures = @('test.mp4', 'test_free.mp4', 'test.avi', 'test_indexed.mkv', 'test.mkv', 'test.wav', 'test.flac')
    foreach ($fx in $fuzzFixtures) {
        $original = [IO.File]::ReadAllBytes((Join-Path $fixtures $fx))
        $crashes = @()
        for ($i = 0; $i -lt $FuzzIterations; $i++) {
            $bytes = [byte[]]$original.Clone()
            $mode = $rng.Next(4)
            if ($mode -eq 0) {
                $n = 1 + $rng.Next(8)
                for ($k = 0; $k -lt $n; $k++) { $bytes[$rng.Next($bytes.Length)] = [byte]$rng.Next(256) }
            } elseif ($mode -eq 1) {
                $cut = $rng.Next($bytes.Length)
                $bytes = $bytes[0..$cut]
            } elseif ($mode -eq 2) {
                $pos = $rng.Next([Math]::Max(1, $bytes.Length - 4))
                foreach ($v in @(0xFF, 0xFF, 0xFF, 0xFF)) { if ($pos -lt $bytes.Length) { $bytes[$pos] = [byte]$v; $pos++ } }
            } else {
                $pos = $rng.Next([Math]::Max(1, $bytes.Length - 4))
                foreach ($v in @(0, 0, 0, 0)) { if ($pos -lt $bytes.Length) { $bytes[$pos] = [byte]$v; $pos++ } }
            }
            $path = Join-Path $fuzzDir ("{0}_{1}{2}" -f [IO.Path]::GetFileNameWithoutExtension($fx), $i, [IO.Path]::GetExtension($fx))
            [IO.File]::WriteAllBytes($path, $bytes)
            $r = Invoke-Vmeta @($path)
            if ($r.TimedOut -or ($r.Code -ne 0 -and $r.Code -ne 1)) { $crashes += ("view #{0} code {1}" -f $i, $r.Code); continue }
            $r = Invoke-Vmeta @($path, '--set', 'title=fuzzed', '--set', 'artist=fuzz')
            if ($r.TimedOut -or ($r.Code -ne 0 -and $r.Code -ne 1)) { $crashes += ("edit #{0} code {1}" -f $i, $r.Code); continue }
            if ($r.Code -eq 0) {
                $r2 = Invoke-Vmeta @($path)
                if ($r2.TimedOut -or ($r2.Code -ne 0 -and $r2.Code -ne 1)) { $crashes += ("re-view #{0} code {1}" -f $i, $r2.Code); continue }
            }
            Remove-Item $path -Force -ErrorAction SilentlyContinue
            Remove-Item "$path.bak" -Force -ErrorAction SilentlyContinue
        }
        Test-Case "fuzz $fx survives $FuzzIterations mutations" { if ($crashes.Count -gt 0) { ($crashes -join '; ') } }
    }
}

Write-Host ("`n{0} passed, {1} failed." -f $script:passed, $script:failed)
if ($script:failed -gt 0) {
    Write-Host "Failures:" -ForegroundColor Red
    $script:failures | ForEach-Object { Write-Host ("  - " + $_) -ForegroundColor Red }
    exit 1
}
exit 0
