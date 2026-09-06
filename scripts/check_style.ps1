# Checks the C sources against the project coding standard (Barr-C base): Yoda comparisons,
# no magic numbers outside #define lines, declarations only at the top of a function and
# initialized, a blank line before every return that follows a statement, at most three
# parameters per function (Win32 callback signatures excepted), no stack arrays, no source
# comments except the documented exceptions, and no unused #define constants.
# Usage: .\check_style.ps1 [-Src <dir>]   Exit code: 0 clean, 1 findings.
param([string]$Src = (Join-Path (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)) 'src'))

$ErrorActionPreference = 'Stop'
$files = Get-ChildItem $Src -Filter *.c
$headers = Get-ChildItem $Src -Filter *.h
$declRe = '^\s+(const\s+|static\s+|volatile\s+)*[A-Za-z_][A-Za-z_0-9]*(\s*\*+\s*|\s+)(const\s+)?[a-z_][a-z_0-9]*(\[[^\]]*\])?\s*(=[^=].*)?;\s*$'
$callbackExceptions = @('gui_window_proc', 'gui_edit_subclass_proc', 'gui_tree_subclass_proc')
$commentExceptions = @('fixed by the Win32 API contract', 'Required by the MSVC linker', 'The compiler emits calls to memset/memcpy', 'without the CRT')
$defineExceptions = @('WIN32_LEAN_AND_MEAN', '_WIN32_WINNT')
$findings = @()
function Add-Finding([string]$rule, [string]$file, [int]$line, [string]$text) {
    $script:findings += ("{0,-28} {1}:{2}: {3}" -f $rule, $file, $line, $text.Trim())
}
foreach ($f in $files) {
    $lines = [IO.File]::ReadAllLines($f.FullName)
    $inFunc = $false; $declZone = $false; $inUnion = $false
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $l = $lines[$i]; $n = $i + 1
        if ($l -eq '{') {
            $prev = if ($i -gt 0) { $lines[$i - 1] } else { '' }
            $inFunc = ($prev -match '\)\s*$'); $declZone = $inFunc
            continue
        }
        if ($l -eq '}') { $inFunc = $false; continue }
        if (-not $inFunc) { continue }
        $trim = $l.Trim()
        if ($trim -match '^union\b') { $inUnion = $true }
        if ($inUnion -and $trim -match '^}') { $inUnion = $false; continue }
        if ($declZone) {
            if ($trim -eq '') { $declZone = $false; continue }
            if ($l -match $declRe -and $trim -notmatch '^(return|goto|break|continue)\b') {
                if ($l -notmatch '=' -and -not $inUnion) { Add-Finding 'uninitialized-declaration' $f.Name $n $l }
                continue
            }
            $declZone = $false
        }
        if ($l -match $declRe -and $trim -notmatch '^(return|goto|break|continue)\b' -and -not $inUnion) {
            Add-Finding 'declaration-after-statements' $f.Name $n $l
        }
        $code = $trim -replace 'L"([^"\\]|\\.)*"', '""' -replace "L'([^'\\]|\\.)*'", "''" -replace "'([^'\\]|\\.)*'", "''"
        if ($code -cmatch '[a-z_\]\)]\s*(==|!=|<=|>=|<|>)\s*(NULL|true|false|[0-9]|[A-Z][A-Z0-9_]{2,}\b)' -and $code -notmatch '^(#|for)') {
            Add-Finding 'non-yoda-comparison' $f.Name $n $l
        }
        if ($trim -match '^return\b') {
            $prev = $lines[$i - 1].Trim()
            if ($prev -ne '' -and $prev -ne '{' -and $prev -notmatch ':$') { Add-Finding 'return-without-blank-line' $f.Name $n $l }
        }
        if ($code -notmatch '^#') {
            $m = [regex]::Matches($code, '(?<![A-Za-z_0-9\.])(0x[0-9A-Fa-f]+|[0-9]+)(u|ull|ul|l)?(?![A-Za-z_0-9\.])')
            foreach ($x in $m) {
                $v = $x.Groups[1].Value
                if ($v -ne '0' -and $v -ne '1') { Add-Finding 'magic-number' $f.Name $n $l; break }
            }
        }
        if ($l -match '^\s+(const\s+)?[A-Za-z_0-9]+\s+[a-z_][a-z_0-9]*\[[^\]]+\]\s*(=|;)' -and $trim -notmatch '^static const') {
            Add-Finding 'stack-array' $f.Name $n $l
        }
    }
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $l = $lines[$i]
        if ($l -match '^(static\s+)?[A-Za-z_0-9\* ]+\s\**([a-z_0-9]+)\((.*)\)\s*$' -and ($i + 1) -lt $lines.Count -and $lines[$i + 1] -eq '{') {
            $name = $matches[2]; $params = $matches[3]
            if ($params -ne 'void' -and ($params.Split(',').Count -gt 3) -and ($callbackExceptions -notcontains $name)) { Add-Finding 'more-than-3-params' $f.Name ($i + 1) $l }
        }
        if ($l -match '^\s*(/\*|//)') {
            $allowed = $false
            foreach ($e in $commentExceptions) { if ($l -match [regex]::Escape($e)) { $allowed = $true } }
            if (-not $allowed) { Add-Finding 'source-comment' $f.Name ($i + 1) $l }
        }
    }
}
$allText = (($files + $headers) | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) -join "`n"
foreach ($f in ($files + $headers)) {
    foreach ($l in [IO.File]::ReadAllLines($f.FullName)) {
        if ($l -match '^#define\s+([A-Z_][A-Z0-9_]*)') {
            $name = $matches[1]
            if (($defineExceptions -notcontains $name) -and (([regex]::Matches($allText, "\b$name\b")).Count -le 1)) { Add-Finding 'unused-define' $f.Name 0 $name }
        }
    }
}
foreach ($h in $headers) {
    $text = [IO.File]::ReadAllText($h.FullName)
    $protos = [regex]::Matches($text, '(?m)^[A-Za-z_][A-Za-z_0-9 \*]*\s\**([a-z_][a-z_0-9]*)\([^;]*\);')
    foreach ($p in $protos) {
        $before = $text.Substring(0, $p.Index)
        if ($before -notmatch '(?s)\*/\s*$') { Add-Finding 'undocumented-prototype' $h.Name 0 $p.Groups[1].Value }
    }
}
if ($findings.Count -eq 0) {
    Write-Host "Style check: clean ($($files.Count) sources, $($headers.Count) headers)."
    exit 0
}
Write-Host "Style check: $($findings.Count) finding(s):"
$findings | ForEach-Object { Write-Host "  $_" }
exit 1
