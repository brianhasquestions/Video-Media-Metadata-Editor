# Generates minimal test media files: test.mp4, test.avi, test.mkv
param([string]$OutDir = ".")

$ascii = [Text.Encoding]::ASCII

function BE16([uint32]$v) { [byte[]]@((($v -shr 8) -band 0xFF), ($v -band 0xFF)) }
function BE32([uint64]$v) { [byte[]]@((($v -shr 24) -band 0xFF), (($v -shr 16) -band 0xFF), (($v -shr 8) -band 0xFF), ($v -band 0xFF)) }
function LE16([uint32]$v) { [byte[]]@(($v -band 0xFF), (($v -shr 8) -band 0xFF)) }
function LE32([uint64]$v) { [byte[]]@(($v -band 0xFF), (($v -shr 8) -band 0xFF), (($v -shr 16) -band 0xFF), (($v -shr 24) -band 0xFF)) }
function Str([string]$s) { ,$ascii.GetBytes($s) }
function Zeros([int]$n) { ,(New-Object byte[] $n) }

# ---------- MP4 ----------
function BoxB([byte[]]$type, [byte[]]$payload) { (BE32 (8 + $payload.Length)) + $type + $payload }
function Box([string]$type, [byte[]]$payload) { BoxB (Str $type) $payload }

function BuildMoov([uint64]$stcoOffset) {
    $mvhd = Box 'mvhd' ((BE32 0) + (BE32 0) + (BE32 0) + (BE32 1000) + (BE32 5000) + (BE32 0x00010000) + (BE16 0x0100) + (Zeros 10) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x40000000) + (Zeros 24) + (BE32 2))
    $tkhd = Box 'tkhd' ((BE32 7) + (BE32 0) + (BE32 0) + (BE32 1) + (BE32 0) + (BE32 5000) + (Zeros 16) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x00010000) + (Zeros 12) + (BE32 0x40000000) + (BE32 0x01400000) + (BE32 0x00F00000))
    $mdhd = Box 'mdhd' ((BE32 0) + (BE32 0) + (BE32 0) + (BE32 30000) + (BE32 150000) + (BE16 0x55C4) + (BE16 0))
    $hdlr = Box 'hdlr' ((BE32 0) + (BE32 0) + (Str 'vide') + (Zeros 12) + (Zeros 1))
    $stsd = Box 'stsd' ((BE32 0) + (BE32 1) + (Box 'avc1' ((Zeros 6) + (BE16 1) + (Zeros 16) + (BE16 320) + (BE16 240) + (Zeros 50))))
    $stco = Box 'stco' ((BE32 0) + (BE32 1) + (BE32 $stcoOffset))
    $stbl = Box 'stbl' ($stsd + $stco)
    $minf = Box 'minf' $stbl
    $mdia = Box 'mdia' ($mdhd + $hdlr + $minf)
    $trak = Box 'trak' ($tkhd + $mdia)
    $dataNam = Box 'data' ((BE32 1) + (BE32 0) + [Text.Encoding]::UTF8.GetBytes('Old Title'))
    $itemNam = BoxB ([byte[]]@(0xA9) + $ascii.GetBytes('nam')) $dataNam
    $dataTrkn = Box 'data' ((BE32 0) + (BE32 0) + (BE16 0) + (BE16 3) + (BE16 12) + (BE16 0))
    $itemTrkn = Box 'trkn' $dataTrkn
    $ilst = Box 'ilst' ($itemNam + $itemTrkn)
    $metaHdlr = Box 'hdlr' ((BE32 0) + (BE32 0) + (Str 'mdir') + (Str 'appl') + (Zeros 8) + (Zeros 1))
    $meta = Box 'meta' ((BE32 0) + $metaHdlr + $ilst)
    $titl3gp = Box 'titl' ((BE32 0) + (BE16 0x55C4) + $ascii.GetBytes('3GP Style Title') + [byte[]]@(0))
    $udta = Box 'udta' ($meta + $titl3gp)
    Box 'moov' ($mvhd + $trak + $udta)
}

$ftyp = Box 'ftyp' ((Str 'isom') + (BE32 0x200) + (Str 'isom') + (Str 'mp41'))
$mdatPayload = $ascii.GetBytes('FAKEVIDEODATA-01')
$probe = BuildMoov 0
$mdatDataOffset = $ftyp.Length + $probe.Length + 8
$moov = BuildMoov $mdatDataOffset
$mdat = Box 'mdat' $mdatPayload
[IO.File]::WriteAllBytes((Join-Path $OutDir 'test.mp4'), [byte[]]($ftyp + $moov + $mdat))

# ---------- AVI ----------
function Chunk([string]$id, [byte[]]$payload) {
    $bytes = (Str $id) + (LE32 $payload.Length) + $payload
    if ($payload.Length % 2 -ne 0) { $bytes += [byte[]]@(0) }
    ,$bytes
}
function ListChunk([string]$type, [byte[]]$payload) { Chunk 'LIST' ((Str $type) + $payload) }

$avih = Chunk 'avih' ((LE32 33333) + (LE32 0) + (LE32 0) + (LE32 0x10) + (LE32 100) + (LE32 0) + (LE32 1) + (LE32 0) + (LE32 320) + (LE32 240) + (Zeros 16))
$strh = Chunk 'strh' ((Str 'vids') + (Str 'MJPG') + (LE32 0) + (LE16 0) + (LE16 0) + (LE32 0) + (LE32 1) + (LE32 30) + (LE32 0) + (LE32 100) + (LE32 0) + (LE32 4294967295) + (LE32 0) + (Zeros 8))
$strf = Chunk 'strf' ((LE32 40) + (LE32 320) + (LE32 240) + (LE16 1) + (LE16 24) + (Str 'MJPG') + (LE32 230400) + (Zeros 16))
$strl = ListChunk 'strl' ($strh + $strf)
$hdrl = ListChunk 'hdrl' ($avih + $strl)
$infoOld = ListChunk 'INFO' ((Chunk 'INAM' ($ascii.GetBytes("Old AVI Title") + [byte[]]@(0))) + (Chunk 'ISFT' ($ascii.GetBytes("gen") + [byte[]]@(0))))
$frame = Chunk '00dc' ($ascii.GetBytes('FAKEFRAME-DATA-1'))
$movi = ListChunk 'movi' $frame
$idx1 = Chunk 'idx1' ((Str '00dc') + (LE32 0x10) + (LE32 4) + (LE32 16))
$aviBody = (Str 'AVI ') + $hdrl + $infoOld + $movi + $idx1
$avi = (Str 'RIFF') + (LE32 $aviBody.Length) + $aviBody
[IO.File]::WriteAllBytes((Join-Path $OutDir 'test.avi'), [byte[]]$avi)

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

$ebmlHdr = El ([byte[]]@(0x1A,0x45,0xDF,0xA3)) (
    (EUInt ([byte[]]@(0x42,0x86)) 1) + (EUInt ([byte[]]@(0x42,0xF7)) 1) +
    (EUInt ([byte[]]@(0x42,0xF2)) 4) + (EUInt ([byte[]]@(0x42,0xF3)) 8) +
    (EStr ([byte[]]@(0x42,0x82)) 'matroska') + (EUInt ([byte[]]@(0x42,0x87)) 4) + (EUInt ([byte[]]@(0x42,0x85)) 2))
$voidPad = El ([byte[]]@(0xEC)) (Zeros 20)
$info = El ([byte[]]@(0x15,0x49,0xA9,0x66)) (
    (EUInt ([byte[]]@(0x2A,0xD7,0xB1)) 1000000) + (EFloat ([byte[]]@(0x44,0x89)) 5000.0) +
    (EStr ([byte[]]@(0x7B,0xA9)) 'Old MKV Title') + $voidPad +
    (EStr ([byte[]]@(0x4D,0x80)) 'gen-mux') + (EStr ([byte[]]@(0x57,0x41)) 'gen-write'))
$video = El ([byte[]]@(0xE0)) ((EUInt ([byte[]]@(0xB0)) 320) + (EUInt ([byte[]]@(0xBA)) 240))
$trackEntry = El ([byte[]]@(0xAE)) (
    (EUInt ([byte[]]@(0xD7)) 1) + (EUInt ([byte[]]@(0x73,0xC5)) 1) + (EUInt ([byte[]]@(0x83)) 1) +
    (EStr ([byte[]]@(0x86)) 'V_TEST') + $video)
$subEntry = El ([byte[]]@(0xAE)) (
    (EUInt ([byte[]]@(0xD7)) 2) + (EUInt ([byte[]]@(0x73,0xC5)) 2) + (EUInt ([byte[]]@(0x83)) 17) +
    (EStr ([byte[]]@(0x86)) 'S_TEXT/UTF8') + (EStr ([byte[]]@(0x22,0xB5,0x9C)) 'eng') + (EStr ([byte[]]@(0x53,0x6E)) 'English subs'))
$tracks = El ([byte[]]@(0x16,0x54,0xAE,0x6B)) ([byte[]]($trackEntry + $subEntry))
$block = El ([byte[]]@(0xA3)) ([byte[]]@(0x81,0x00,0x00,0x00) + $ascii.GetBytes('FAKEBLOCK'))
$cluster = El ([byte[]]@(0x1F,0x43,0xB6,0x75)) ((EUInt ([byte[]]@(0xE7)) 0) + $block)
$segment = El ([byte[]]@(0x18,0x53,0x80,0x67)) ([byte[]]($info + $tracks + $cluster))
[IO.File]::WriteAllBytes((Join-Path $OutDir 'test.mkv'), [byte[]]($ebmlHdr + $segment))

Write-Host "Generated test.mp4 ($((Get-Item (Join-Path $OutDir 'test.mp4')).Length) bytes), test.avi ($((Get-Item (Join-Path $OutDir 'test.avi')).Length) bytes), test.mkv ($((Get-Item (Join-Path $OutDir 'test.mkv')).Length) bytes)"
