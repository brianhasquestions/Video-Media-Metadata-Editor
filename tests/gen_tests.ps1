# Generates synthetic test media files covering every supported container and the layout
# variants the editors special-case. Usage: .\gen_tests.ps1 [-OutDir <dir>]
param([string]$OutDir = ".")

$ErrorActionPreference = 'Stop'
$ascii = [Text.Encoding]::ASCII
$utf8 = New-Object Text.UTF8Encoding($false)
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir | Out-Null }

function BE16([uint32]$v) { [byte[]]@((($v -shr 8) -band 0xFF), ($v -band 0xFF)) }
function BE24([uint32]$v) { [byte[]]@((($v -shr 16) -band 0xFF), (($v -shr 8) -band 0xFF), ($v -band 0xFF)) }
function BE32([uint64]$v) { [byte[]]@((($v -shr 24) -band 0xFF), (($v -shr 16) -band 0xFF), (($v -shr 8) -band 0xFF), ($v -band 0xFF)) }
function BE64([uint64]$v) { [byte[]]((BE32 ($v -shr 32)) + (BE32 ($v -band 0xFFFFFFFF))) }
function LE16([uint32]$v) { [byte[]]@(($v -band 0xFF), (($v -shr 8) -band 0xFF)) }
function LE32([uint64]$v) { [byte[]]@(($v -band 0xFF), (($v -shr 8) -band 0xFF), (($v -shr 16) -band 0xFF), (($v -shr 24) -band 0xFF)) }
function Str([string]$s) { ,$ascii.GetBytes($s) }
function Utf8([string]$s) { ,$utf8.GetBytes($s) }
function Zeros([int]$n) { ,(New-Object byte[] $n) }
function WriteFile([string]$name, [byte[]]$bytes) {
    $path = Join-Path $OutDir $name
    [IO.File]::WriteAllBytes($path, $bytes)
    Write-Host ("  {0} ({1} bytes)" -f $name, $bytes.Length)
}

# ---------- MP4 ----------
function BoxB([byte[]]$type, [byte[]]$payload) { (BE32 (8 + $payload.Length)) + $type + $payload }
function Box([string]$type, [byte[]]$payload) { BoxB (Str $type) $payload }
function IlstText([string]$atom, [string]$text) {
    $data = Box 'data' ((BE32 1) + (BE32 0) + (Utf8 $text))
    if ($atom.StartsWith('(c)')) { BoxB ([byte[]]@(0xA9) + $ascii.GetBytes($atom.Substring(3))) $data } else { Box $atom $data }
}
function BuildMoov([uint64]$stcoOffset, [string]$layout) {
    $mvhd = Box 'mvhd' ((BE32 0) + (BE32 0) + (BE32 0) + (BE32 1000) + (BE32 5000) + (BE32 0x00010000) + (BE16 0x0100) + (Zeros 10) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x40000000) + (Zeros 24) + (BE32 2))
    $tkhd = Box 'tkhd' ((BE32 7) + (BE32 0) + (BE32 0) + (BE32 1) + (BE32 0) + (BE32 5000) + (Zeros 16) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x40000000) + (BE32 0x01400000) + (BE32 0x00F00000))
    $mdhd = Box 'mdhd' ((BE32 0) + (BE32 0) + (BE32 0) + (BE32 30000) + (BE32 150000) + (BE16 0x55C4) + (BE16 0))
    $hdlr = Box 'hdlr' ((BE32 0) + (BE32 0) + (Str 'vide') + (Zeros 12) + (Zeros 1))
    $stsd = Box 'stsd' ((BE32 0) + (BE32 1) + (Box 'mp4v' ((Zeros 6) + (BE16 1) + (Zeros 16) + (BE16 320) + (BE16 240) + (Zeros 50))))
    $stts = Box 'stts' ((BE32 0) + (BE32 1) + (BE32 1) + (BE32 150000))
    $stsc = Box 'stsc' ((BE32 0) + (BE32 1) + (BE32 1) + (BE32 1) + (BE32 1))
    $stsz = Box 'stsz' ((BE32 0) + (BE32 16) + (BE32 1))
    $stco = Box 'stco' ((BE32 0) + (BE32 1) + (BE32 $stcoOffset))
    $stbl = Box 'stbl' ($stsd + $stts + $stsc + $stsz + $stco)
    $minf = Box 'minf' $stbl
    $mdia = Box 'mdia' ($mdhd + $hdlr + $minf)
    $trak = Box 'trak' ($tkhd + $mdia)
    $metaHdlr = Box 'hdlr' ((BE32 0) + (BE32 0) + (Str 'mdir') + (Str 'appl') + (Zeros 8) + (Zeros 1))
    switch ($layout) {
        'standard' {
            $dataTrkn = Box 'data' ((BE32 0) + (BE32 0) + (BE16 0) + (BE16 3) + (BE16 12) + (BE16 0))
            $ilst = Box 'ilst' ((IlstText '(c)nam' 'Old Title') + (Box 'trkn' $dataTrkn) + (IlstText '(c)ART' 'Old Artist'))
            $meta = Box 'meta' ((BE32 0) + $metaHdlr + $ilst)
            $titl3gp = Box 'titl' ((BE32 0) + (BE16 0x55C4) + $ascii.GetBytes('3GP Style Title') + [byte[]]@(0))
            $udta = Box 'udta' ($meta + $titl3gp)
            return Box 'moov' ($mvhd + $trak + $udta)
        }
        'topmeta' {
            $ilst = Box 'ilst' (IlstText '(c)nam' 'Top Meta Title')
            $meta = Box 'meta' ((BE32 0) + $metaHdlr + $ilst)
            return Box 'moov' ($mvhd + $trak + $meta)
        }
        'qtudta' {
            $text = $ascii.GetBytes('QuickTime Title')
            $qtNam = BoxB ([byte[]]@(0xA9) + $ascii.GetBytes('nam')) ((BE16 $text.Length) + (BE16 0) + $text)
            $udta = Box 'udta' $qtNam
            return Box 'moov' ($mvhd + $trak + $udta)
        }
        'notags' {
            return Box 'moov' ($mvhd + $trak)
        }
    }
}
function BuildMp4([string]$layout, [string]$order, [int]$freeSize) {
    $ftyp = Box 'ftyp' ((Str 'isom') + (BE32 0x200) + (Str 'isom') + (Str 'mp41'))
    $mdat = Box 'mdat' ($ascii.GetBytes('FAKEVIDEODATA-01'))
    $free = if ($freeSize -gt 0) { Box 'free' (Zeros ($freeSize - 8)) } else { [byte[]]@() }
    if ($order -eq 'moovlast') {
        $mdatDataOffset = $ftyp.Length + 8
        $moov = BuildMoov $mdatDataOffset $layout
        return [byte[]]($ftyp + $mdat + $moov)
    }
    $probe = BuildMoov 0 $layout
    $mdatDataOffset = $ftyp.Length + $probe.Length + $free.Length + 8
    $moov = BuildMoov $mdatDataOffset $layout
    return [byte[]]($ftyp + $moov + $free + $mdat)
}

Write-Host "Generating fixtures in $OutDir"
WriteFile 'test.mp4' (BuildMp4 'standard' 'moovfirst' 0)
WriteFile 'test_moovlast.mp4' (BuildMp4 'standard' 'moovlast' 0)
WriteFile 'test_free.mp4' (BuildMp4 'standard' 'moovfirst' 512)
WriteFile 'test_topmeta.mp4' (BuildMp4 'topmeta' 'moovfirst' 0)
WriteFile 'test_qt.mp4' (BuildMp4 'qtudta' 'moovfirst' 0)
WriteFile 'test_notags.mp4' (BuildMp4 'notags' 'moovfirst' 0)

# ---------- RIFF (AVI / WAVE) ----------
function Chunk([string]$id, [byte[]]$payload) {
    $bytes = (Str $id) + (LE32 $payload.Length) + $payload
    if ($payload.Length % 2 -ne 0) { $bytes += [byte[]]@(0) }
    ,$bytes
}
function ListChunk([string]$type, [byte[]]$payload) { Chunk 'LIST' ((Str $type) + $payload) }
function RiffFile([string]$form, [byte[]]$body) {
    $all = (Str $form) + $body
    [byte[]]((Str 'RIFF') + (LE32 $all.Length) + $all)
}

$avih = Chunk 'avih' ((LE32 33333) + (LE32 0) + (LE32 0) + (LE32 0x10) + (LE32 100) + (LE32 0) + (LE32 1) + (LE32 0) + (LE32 320) + (LE32 240) + (Zeros 16))
$strh = Chunk 'strh' ((Str 'vids') + (Str 'MJPG') + (LE32 0) + (LE16 0) + (LE16 0) + (LE32 0) + (LE32 1) + (LE32 30) + (LE32 0) + (LE32 100) + (LE32 0) + (LE32 4294967295) + (LE32 0) + (Zeros 8))
$strf = Chunk 'strf' ((LE32 40) + (LE32 320) + (LE32 240) + (LE16 1) + (LE16 24) + (Str 'MJPG') + (LE32 230400) + (Zeros 16))
$strl = ListChunk 'strl' ($strh + $strf)
$hdrl = ListChunk 'hdrl' ($avih + $strl)
$infoOld = ListChunk 'INFO' ((Chunk 'INAM' ($ascii.GetBytes("Old AVI Title") + [byte[]]@(0))) + (Chunk 'ISFT' ($ascii.GetBytes("gen") + [byte[]]@(0))))
$frame = Chunk '00dc' ($ascii.GetBytes('FAKEFRAME-DATA-1'))
$movi = ListChunk 'movi' $frame
$idx1 = Chunk 'idx1' ((Str '00dc') + (LE32 0x10) + (LE32 4) + (LE32 16))
WriteFile 'test.avi' (RiffFile 'AVI ' ($hdrl + $infoOld + $movi + $idx1))
WriteFile 'test_noinfo.avi' (RiffFile 'AVI ' ($hdrl + $movi + $idx1))

$fmt = Chunk 'fmt ' ((LE16 1) + (LE16 2) + (LE32 44100) + (LE32 176400) + (LE16 4) + (LE16 16))
$pcm = New-Object byte[] 17640
$data = Chunk 'data' $pcm
$wavInfo = ListChunk 'INFO' ((Chunk 'INAM' ($ascii.GetBytes("Old WAV Title") + [byte[]]@(0))) + (Chunk 'IART' ($ascii.GetBytes("Old WAV Artist") + [byte[]]@(0))))
WriteFile 'test.wav' (RiffFile 'WAVE' ($fmt + $data + $wavInfo))
WriteFile 'test_noinfo.wav' (RiffFile 'WAVE' ($fmt + $data))

# ---------- MKV ----------
function ESize([int]$n) {
    if ($n -lt 127) { ,[byte[]]@($n -bor 0x80) }
    else { ,[byte[]]@((0x40 -bor (($n -shr 8) -band 0x3F)), ($n -band 0xFF)) }
}
function El([byte[]]$id, [byte[]]$data) { $id + (ESize $data.Length) + $data }
function EUInt([byte[]]$id, [uint64]$v) {
    $bytes = @()
    do { $bytes = ,([byte]($v -band 0xFF)) + $bytes; $v = $v -shr 8 } while ($v -gt 0)
    El $id ([byte[]]$bytes)
}
function EStr([byte[]]$id, [string]$s) { El $id ([Text.Encoding]::UTF8.GetBytes($s)) }
function EFloat([byte[]]$id, [double]$v) {
    $le = [BitConverter]::GetBytes([float]$v); [Array]::Reverse($le); El $id ([byte[]]$le)
}
function EVoid([int]$dataBytes) { El ([byte[]]@(0xEC)) (Zeros $dataBytes) }

$idEbml = [byte[]]@(0x1A,0x45,0xDF,0xA3); $idSegment = [byte[]]@(0x18,0x53,0x80,0x67)
$idInfo = [byte[]]@(0x15,0x49,0xA9,0x66); $idTracks = [byte[]]@(0x16,0x54,0xAE,0x6B)
$idCluster = [byte[]]@(0x1F,0x43,0xB6,0x75); $idTags = [byte[]]@(0x12,0x54,0xC3,0x67)
$idSeekHead = [byte[]]@(0x11,0x4D,0x9B,0x74)

$ebmlHdr = El $idEbml (
    (EUInt ([byte[]]@(0x42,0x86)) 1) + (EUInt ([byte[]]@(0x42,0xF7)) 1) +
    (EUInt ([byte[]]@(0x42,0xF2)) 4) + (EUInt ([byte[]]@(0x42,0xF3)) 8) +
    (EStr ([byte[]]@(0x42,0x82)) 'matroska') + (EUInt ([byte[]]@(0x42,0x87)) 4) + (EUInt ([byte[]]@(0x42,0x85)) 2))
function BuildInfo([string]$title, [int]$voidBytes) {
    $body = (EUInt ([byte[]]@(0x2A,0xD7,0xB1)) 1000000) + (EFloat ([byte[]]@(0x44,0x89)) 5000.0)
    if ($title) { $body += EStr ([byte[]]@(0x7B,0xA9)) $title }
    if ($voidBytes -gt 0) { $body += EVoid $voidBytes }
    $body += (EStr ([byte[]]@(0x4D,0x80)) 'gen-mux') + (EStr ([byte[]]@(0x57,0x41)) 'gen-write')
    El $idInfo $body
}
$video = El ([byte[]]@(0xE0)) ((EUInt ([byte[]]@(0xB0)) 320) + (EUInt ([byte[]]@(0xBA)) 240))
$trackEntry = El ([byte[]]@(0xAE)) (
    (EUInt ([byte[]]@(0xD7)) 1) + (EUInt ([byte[]]@(0x73,0xC5)) 1) + (EUInt ([byte[]]@(0x83)) 1) +
    (EStr ([byte[]]@(0x86)) 'V_TEST') + $video)
$subEntry = El ([byte[]]@(0xAE)) (
    (EUInt ([byte[]]@(0xD7)) 2) + (EUInt ([byte[]]@(0x73,0xC5)) 2) + (EUInt ([byte[]]@(0x83)) 17) +
    (EStr ([byte[]]@(0x86)) 'S_TEXT/UTF8') + (EStr ([byte[]]@(0x22,0xB5,0x9C)) 'eng') + (EStr ([byte[]]@(0x53,0x6E)) 'English subs'))
$tracks = El $idTracks ([byte[]]($trackEntry + $subEntry))
$block = El ([byte[]]@(0xA3)) ([byte[]]@(0x81,0x00,0x00,0x00) + $ascii.GetBytes('FAKEBLOCK'))
$cluster = El $idCluster ((EUInt ([byte[]]@(0xE7)) 0) + $block)
function SimpleTag([string]$name, [string]$value) {
    El ([byte[]]@(0x67,0xC8)) ((EStr ([byte[]]@(0x45,0xA3)) $name) + (EStr ([byte[]]@(0x44,0x7A)) 'und') + (EStr ([byte[]]@(0x44,0x87)) $value))
}
function GlobalTag([byte[]]$simpleTags) {
    $targets = El ([byte[]]@(0x63,0xC0)) (EUInt ([byte[]]@(0x68,0xCA)) 50)
    El ([byte[]]@(0x73,0x73)) ($targets + $simpleTags)
}
function TrackTag([byte[]]$simpleTags) {
    $targets = El ([byte[]]@(0x63,0xC0)) ((EUInt ([byte[]]@(0x68,0xCA)) 30) + (EUInt ([byte[]]@(0x63,0xC5)) 1))
    El ([byte[]]@(0x73,0x73)) ($targets + $simpleTags)
}
function SeekEntry([byte[]]$id, [uint64]$position) {
    $seekId = ([byte[]]@(0x53,0xAB)) + [byte[]]@(0x84) + $id
    $seekPos = ([byte[]]@(0x53,0xAC)) + [byte[]]@(0x88) + (BE64 $position)
    El ([byte[]]@(0x4D,0xBB)) ($seekId + $seekPos)
}
# Simple file: no SeekHead, Info with 120 bytes of Void slack, Tracks, Cluster. Short title edits
# fit in place; a title that outgrows the slack and any Tags edit must fail cleanly (no SeekHead).
$segment = El $idSegment ([byte[]]((BuildInfo 'Old MKV Title' 120) + $tracks + $cluster))
WriteFile 'test.mkv' ([byte[]]($ebmlHdr + $segment))

# Indexed file: SeekHead (with Void slack after it), Info, Tracks, Cluster, Tags (global + track tag)
# with a Void after Tags so small edits fit in place and large ones relocate.
function BuildIndexedMkv([string]$name, [int]$tagsVoid, [bool]$withTags) {
    $seekHeadSize = 4 + 1 + (3 * 21)
    $seekVoid = 60
    $info = BuildInfo 'Indexed Title' 0
    $tagsEl = [byte[]]@()
    if ($withTags) {
        $tagsEl = El $idTags ((GlobalTag ((SimpleTag 'ARTIST' 'Old Artist') + (SimpleTag 'COMMENT' 'Old Comment'))) + (TrackTag (SimpleTag 'BPS' '1000')))
    }
    $posInfo = $seekHeadSize + $seekVoid
    $posTracks = $posInfo + $info.Length
    $posTags = $posTracks + $tracks.Length + $cluster.Length
    $seekHead = El $idSeekHead ((SeekEntry $idInfo $posInfo) + (SeekEntry $idTracks $posTracks) + (SeekEntry $idTags $posTags))
    if ($seekHead.Length -ne $seekHeadSize) { throw "SeekHead size mismatch: $($seekHead.Length)" }
    $body = $seekHead + (EVoid ($seekVoid - 2)) + $info + $tracks + $cluster + $tagsEl
    if ($tagsVoid -gt 0) { $body += EVoid ($tagsVoid - 2) }
    $seg = El $idSegment ([byte[]]$body)
    WriteFile $name ([byte[]]($ebmlHdr + $seg))
}
BuildIndexedMkv 'test_indexed.mkv' 200 $true
BuildIndexedMkv 'test_indexed_tight.mkv' 0 $true
BuildIndexedMkv 'test_indexed_notags.mkv' 0 $false

# ---------- FLAC ----------
function FlacBlock([int]$type, [byte[]]$payload, [bool]$last) {
    $flag = if ($last) { 0x80 } else { 0 }
    ([byte[]]@($type -bor $flag)) + (BE24 $payload.Length) + $payload
}
function VorbisComment([string]$vendor, [string[]]$comments) {
    $v = $utf8.GetBytes($vendor)
    $bytes = (LE32 $v.Length) + $v + (LE32 $comments.Length)
    foreach ($c in $comments) { $cb = $utf8.GetBytes($c); $bytes += (LE32 $cb.Length) + $cb }
    ,$bytes
}
$packed = ([uint64]44100 -shl 44) -bor ([uint64]1 -shl 41) -bor ([uint64]15 -shl 36) -bor [uint64]44100
$streaminfo = (BE16 4096) + (BE16 4096) + (BE24 0) + (BE24 0) + (BE64 $packed) + (Zeros 16)
$vc = VorbisComment 'gen-flac' @('TITLE=Old FLAC Title', 'ARTIST=Old FLAC Artist', 'TRACKNUMBER=2', 'TRACKTOTAL=9', 'ALBUM=Old Album')
$fakeFrames = $ascii.GetBytes('FAKEFLACFRAMES-0123456789')
WriteFile 'test.flac' ([byte[]]((Str 'fLaC') + (FlacBlock 0 $streaminfo $false) + (FlacBlock 4 $vc $false) + (FlacBlock 1 (Zeros 64) $true) + $fakeFrames))
WriteFile 'test_tight.flac' ([byte[]]((Str 'fLaC') + (FlacBlock 0 $streaminfo $false) + (FlacBlock 4 $vc $true) + $fakeFrames))
WriteFile 'test_nocomment.flac' ([byte[]]((Str 'fLaC') + (FlacBlock 0 $streaminfo $true) + $fakeFrames))
$id3 = (Str 'ID3') + [byte[]]@(3, 0, 0) + [byte[]]@(0, 0, 0, 10) + (Zeros 10)
WriteFile 'test_id3.flac' ([byte[]]($id3 + (Str 'fLaC') + (FlacBlock 0 $streaminfo $false) + (FlacBlock 4 $vc $true) + $fakeFrames))

# ---------- Images and non-media ----------
Add-Type -AssemblyName System.Drawing
$bmp = New-Object Drawing.Bitmap 4, 3
for ($x = 0; $x -lt 4; $x++) { for ($y = 0; $y -lt 3; $y++) { $bmp.SetPixel($x, $y, [Drawing.Color]::FromArgb(255, 40 * $x, 60 * $y, 128)) } }
$bmp.Save((Join-Path $OutDir 'cover.png'), [Drawing.Imaging.ImageFormat]::Png)
$bmp.Save((Join-Path $OutDir 'cover.jpg'), [Drawing.Imaging.ImageFormat]::Jpeg)
$bmp.Dispose()
Write-Host "  cover.png, cover.jpg"
[IO.File]::WriteAllText((Join-Path $OutDir 'notmedia.txt'), "This is not a media file.`r`n")
WriteFile 'fake.flv' ((Str 'FLV') + [byte[]]@(1, 5, 0, 0, 0, 9) + (Zeros 32))
Write-Host "Done."
