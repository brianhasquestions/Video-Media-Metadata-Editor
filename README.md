# Media Metadata Editor (vmeta)

A Windows media metadata viewer and editor written in C directly against the Win32 API - **no C
runtime at all**. It parses container structures itself (no ffmpeg, no third-party libraries) and
builds as two small executables from one shared core:

- **`vmeta.exe`** - command-line viewer/editor (~125 KB, depends only on KERNEL32 and SHELL32)
- **`vmetagui.exe`** - GUI with a header tree view and an edit panel (~130 KB, adds USER32/GDI32/COMCTL32/COMDLG32/DWMAPI/UXTHEME/ADVAPI32)

Every edit path is exercised by `tests\run_tests.ps1`: synthetic fixtures for each container layout
the editors special-case, round trips of every key, dry-run and backup checks, a mutation fuzz loop,
and (when FFmpeg is installed) ffprobe read-back plus a full decode of ffmpeg-generated files after
editing. The parser has also been exercised against a 600+ file real-world library, including a
25 GB Matroska remux.

## Supported containers

| Format | View | Edit |
|---|---|---|
| **MP4 / MOV / M4A / 3GP** (ISO Base Media) | Full box tree: `ftyp`, `mvhd`, `tkhd`, `mdhd`, `hdlr`, `stsd` codec info, iTunes-style `ilst` tags (under `moov/udta/meta` or `moov/meta`), QuickTime `©xxx` and 3GP text atoms under `udta`, `free`/`skip` previews | All text keys, `track`/`disc` pairs, and `cover` (JPEG/PNG). Written **in place** when `moov` is the last box or fits in adjacent `free` space; otherwise the file is rewritten with `stco`/`co64` patched and 1 KB of padding reserved so the next edit is in place. Editing a key removes its QuickTime/3GP duplicate under `udta` |
| **AVI** (RIFF) | Full chunk tree: `avih`, `strh`, `strf` (video + audio), `idx1`, OpenDML `dmlh`, INFO tags | All INFO keys as **UTF-8** (legacy ANSI values still decode). Old INFO list is JUNK-ed in place and the new one appended - no stream data or index offsets move |
| **MKV / WebM** (EBML) | Full element tree with ~70 decoded element types; cluster data is skipped via the SeekHead index | **Title** in SegmentInfo (in place, or SegmentInfo relocated with the SeekHead updated) and **every other key as a SimpleTag of the global Tag** in `Tags` (rewritten in place when it fits, otherwise relocated to the end of the file with the SeekHead updated; created when missing) |
| **WAVE** (RIFF) | `fmt ` (incl. WAVE_FORMAT_EXTENSIBLE), `data` size and duration, `fact`, Broadcast Wave `bext`, `cue `, `adtl` labels, INFO tags | Same INFO strategy as AVI |
| **FLAC** | STREAMINFO, SEEKTABLE, APPLICATION, VORBIS_COMMENT (every field), CUESHEET, PICTURE (type, MIME, dimensions), PADDING; a leading ID3v2 tag is skipped | Vorbis comments (all text keys, `track`/`disc` with TOTAL fields) and the front-cover PICTURE block. In place when the new blocks fit in the existing metadata region (surplus becomes PADDING); otherwise rewritten with 8 KB of padding reserved |

Detection is by file signature, not extension. Known unsupported formats (FLV, MPEG program and
transport streams, ASF/WMV, Ogg, RF64, WebP, ID3-tagged MP3) are named in the error message so you
know what the file actually is.

## Keys

`vmeta --keys` prints the table. Every key maps to the native field of each container:

| Key | MP4 | AVI / WAVE | MKV (SimpleTag) | FLAC (Vorbis) |
|---|---|---|---|---|
| title | `©nam` | INAM | SegmentInfo Title | TITLE |
| artist, album, year, comment, genre, encoder, description, copyright, keywords | `©ART`, `©alb`, `©day`, `©cmt`, `©gen`, `©too`, `desc`, `cprt`, `keyw` | IART, IPRD, ICRD, ICMT, IGNR, ISFT, ISBJ, ICOP, IKEY | ARTIST, ALBUM, DATE_RELEASED, COMMENT, GENRE, ENCODER, DESCRIPTION, COPYRIGHT, KEYWORDS | same names |
| albumartist, composer, lyrics | `aART`, `©wrt`, `©lyr` | - | ALBUM_ARTIST, COMPOSER, LYRICS | ALBUMARTIST, COMPOSER, LYRICS |
| engineer, source, technician, language | - | IENG, ISRC, ITCH, ILNG | - | LANGUAGE only |
| track (`n` or `n/total`) | `trkn` | IPRT | PART_NUMBER | TRACKNUMBER + TRACKTOTAL |
| disc (`n` or `n/total`) | `disk` | - | - | DISCNUMBER + DISCTOTAL |
| cover (path of a JPEG/PNG) | `covr` | - | - | PICTURE type 3 |

A key that a container does not support is refused before anything is written.

## Command-line usage

```
vmeta [options] <file>... [--set <key>=<value>]... [--remove <key>]...

  --json       print a JSON array (one object per file: file, size, format, tags) instead of text
  --summary    print the metadata summary only (no header tree)
  --dry-run    show what an edit would do (in place or rewrite, how much padding) without writing
  --backup     keep the original as <file>.bak
  --keys       list every key and the containers that support it
```

`<file>` may contain `*` and `?` wildcards in its final component, and several files can be given;
edits apply to all of them. Exit codes: 0 success, 1 a file could not be read or edited, 2 usage error.

```bash
vmeta movie.mp4 --set "title=My Movie" --set year=2026 --set track=3/12 --set cover=front.jpg
vmeta *.flac --set albumartist="Various" --backup
vmeta concert.mkv --remove comment --dry-run
vmeta library\*.mkv --json > tags.json
```

Rewrites go through a temporary file that replaces the original with `ReplaceFileW`, so attributes,
ACLs, and the creation time are preserved. Fragmented MP4 (`moof`/`mvex`) and multi-RIFF OpenDML
AVI files are refused for editing rather than risk corruption. A Matroska file without a SeekHead
can only take edits that fit in place.

## GUI usage

Run `vmetagui.exe`, open a file (**Open...**, Ctrl+O, drag-and-drop, or a command-line argument).
The tree opens with a **Metadata values** branch showing every editable key's current value,
followed by the complete header tree. The key list only offers keys the loaded container supports.
Selecting a key fills the Value box; **Set** (or Enter in the Value box) writes it, **Remove**
deletes it. For `cover`, Set opens an image picker when the Value box does not already hold an
image path. The tree reloads after every edit and the status bar reports what happened (in place
or rewritten). Right-click the tree to copy a line or a whole subtree, expand or collapse
everything, or reload. F5 reloads, Ctrl+T switches the light/dark theme (remembered per user),
Tab moves between controls, F1 lists the shortcuts.

The interface is per-monitor DPI aware: controls, fonts, and the window scale with the display
and re-scale when moved between monitors.

## Building

Requires Visual Studio with the C++ x64 toolset.

**Visual Studio:** open `VideoMetadataEditor.sln` and build. Two projects (console + GUI), x64
Debug and Release, output under `build\`.

**Command line:** run `scripts\build.bat` (locates MSVC via `vswhere`, or use any x64 developer
prompt). `scripts\build.bat /strict` adds `/WX`. Produces `build\vmeta.exe` and `build\vmetagui.exe`.

Both paths compile at `/W4` (warning-free), optimize for size (`/O1`), and build with **no CRT**:
`/Zl /GS-`, `link /NODEFAULTLIB`, custom entry points (`entry_main` / `entry_gui`), a private
`memset`/`memcpy` built on `__stosb`/`__movsb`, and `_fltused` defined by hand.

## Coding standard

The sources follow a Barr-C style: Yoda comparisons, Allman braces, every variable declared and
initialized at the top of its function, `goto cleanup` error handling with a single return, a
blank line before each return, named constants for every number, at most three parameters per
function (context structs otherwise; Win32 callback signatures are the one exception), heap
buffers only, no CRT, and comments only in headers as a `Summary:/Inputs:/Outputs:` block per
function. `scripts\check_style.ps1` enforces these rules mechanically and runs as the first test
case of `tests\run_tests.ps1` and in CI.

## Testing

```
powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1 [-NoBuild] [-FuzzIterations 150] [-SkipFfmpeg] [-Filter <substring>]
```

The runner builds strictly, generates fixtures with `tests\gen_tests.ps1` (every container, plus
MP4 layouts with `moov` last / a `free` box / `moov/meta` / QuickTime `udta` atoms, MKV files with
and without a SeekHead and Tags, FLAC files with and without padding or an ID3 prefix), then runs
the functional suite, ffprobe/ffmpeg cross-checks when FFmpeg is on the PATH, a GUI smoke test,
and a byte-mutation fuzz loop that asserts the viewer and editors never crash or hang. The GitHub
Actions workflow runs the same script on every push.

## Source layout

| File | Role |
|---|---|
| `platform.c/.h` | Win32-only runtime: heap, strings, UTF-8, byte buffers, file I/O, atomic replace, wildcard expansion, console output |
| `image.c/.h` | JPEG/PNG probing (kind, MIME type, dimensions) shared by the MP4 and FLAC cover-art writers |
| `meta_keys.c/.h` | Key table with per-container capability mask and native field names; pair/image validation |
| `format.c/.h` | Signature detection and the per-format operation table (tree, read tags, edit) |
| `doc.c/.h` | Document tree shared by the console printer and the GUI tree view |
| `riff.c/.h` | Shared RIFF chunk walker and INFO list reader/writer used by `avi.c` and `wave.c` |
| `mp4.c`, `avi.c`, `wave.c`, `mkv.c`, `flac.c` | Container parsers and editors |
| `main.c`, `gui_main.c` | Console and GUI front-ends |
