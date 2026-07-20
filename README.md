# Media Metadata Editor (vmeta)

A Windows media metadata viewer and editor written in C directly against the Win32 API - **no C
runtime at all**. It parses container structures itself (no ffmpeg, no third-party libraries) and
builds as two small executables from one shared core:

- **`vmeta.exe`** - command-line viewer/editor (~48 KB, depends only on KERNEL32 and SHELL32)
- **`vmetagui.exe`** - GUI with a header tree view and an edit panel (~52 KB, adds USER32/GDI32/COMCTL32/COMDLG32)

Edits made by vmeta have been validated against FFmpeg's demuxers (`ffprobe` reads back every tag
it writes), and the parser has been exercised against a 600+ file real-world library, including a
25 GB Matroska remux.

## Supported containers

| Format | View | Edit |
|---|---|---|
| **MP4 / MOV / 3GP / M4A** (ISO Base Media) | Full box tree: `ftyp`, `mvhd`, `tkhd`, `mdhd`, `hdlr` (with track-type labels), `stsd` codec info, iTunes-style `ilst` tags (incl. composer, album artist, track/disc numbers, cover art), 3GP `udta` text boxes (UTF-8/UTF-16), `free`/`skip` content preview | Set/remove all nine keys as `ilst` tags; chunk-offset tables (`stco`/`co64`) are patched so files stay playable |
| **AVI** (RIFF) | Full chunk tree: `avih`, `strh`, `strf` (video + audio), `idx1`, OpenDML `dmlh`, INFO tags | Set/remove all nine keys in the `INFO` list (old list is JUNK-ed in place, new list appended - no offsets move) |
| **MKV / WebM** (EBML) | Full element tree with ~70 decoded element types (segment info, tracks with type labels, chapters, tags, attachments); cluster data is skipped via the SeekHead index, so even huge files list in under a second | Set/remove the segment **title**. Fits in place when possible; otherwise SegmentInfo is relocated to the end of the file and the SeekHead index is rebuilt to point at it (the same approach mkvpropedit uses) |

Detection is by file signature, not extension - a misnamed file is identified honestly. Known
unsupported formats (FLV, MPEG program/transport streams, ASF/WMV, Ogg, WAVE, ID3/MP3) are named
in the error message so you know what the file actually is.

Metadata keys: `title`, `artist`, `album`, `year`, `comment`, `genre`, `encoder`, `description`,
`copyright` - mapped per container (e.g. `title` -> `©nam` in MP4, `INAM` in AVI; `description` ->
`desc` / `ISBJ`, the fields VLC reads). Matroska editing is title-only by design; other Matroska
tags are displayed read-only from the `Tags` element.

## Building

Requires Visual Studio with the C++ x64 toolset.

**Visual Studio:** open `VideoMetadataEditor.sln` and build. Two projects (console + GUI), x64
Debug and Release, output under `build\`. Sources and headers are organized into Solution Explorer
filters.

**Command line:** run `build.bat` (locates MSVC via `vswhere`, or use any x64 developer prompt).
Produces `build\vmeta.exe` and `build\vmetagui.exe`.

Both paths compile at `/W4` (warning-free), optimize for size (`/O1`), and build with **no CRT**:
`/Zl /GS-`, `link /NODEFAULTLIB`, custom entry points (`entry_main` / `entry_gui`), a private
`memset`/`memcpy` built on `__stosb`/`__movsb`, and `_fltused` defined by hand. The Debug
configurations disable `/RTC` and Just My Code (both require CRT support) but keep full PDBs.

## GUI usage

Run `vmetagui.exe`, open a file (the **Open** button, drag-and-drop, or a command-line argument).
The tree opens with a **Metadata values** branch showing every editable key's current value,
followed by the complete header tree. Selecting a key in the bottom panel fills the Value box with
its current value; **Set** writes it, **Remove** deletes it. The tree reloads after every edit,
and errors (including why an edit was refused) appear in message boxes.

The interface ships with sleek dark and light themes - the **Light**/**Dark** button in the bottom
panel switches live (window, tree, controls, and title bar), and the choice is remembered per user
across runs.

## Command-line usage

```
vmeta <file>                          view: metadata summary + full header tree
vmeta <file> --set key=value [...]    set one or more keys
vmeta <file> --remove key [...]       remove one or more keys
```

Example:

```
vmeta movie.mp4 --set "title=My Movie" --set year=2026 --remove comment
```

Editing rewrites MP4 and AVI files through a temporary file that atomically replaces the original;
Matroska edits are performed in place (title relocation appends a rebuilt SegmentInfo and voids the
old one, so the file only ever grows by a few dozen bytes). Fragmented MP4 (`moof`) and multi-RIFF
OpenDML AVI files are refused for editing rather than risk corruption.

## Layout

| Path | Purpose |
|---|---|
| `src/platform.h/.c` | Win32-only foundation: heap allocation, bounded strings, string builder (all formatting), byte buffers with splicing, endian readers, chunked file I/O, console output (capturable for the GUI) |
| `src/doc.h/.c` | Generic document tree built by parsers, printed by the CLI, displayed by the GUI |
| `src/format.h/.c` | Signature-based container detection, including named unsupported formats |
| `src/meta_keys.h/.c` | Key table (name -> per-container mapping) and tag-value sets |
| `src/mp4.h/.c` | ISO-BMFF parser, tree builder, `ilst` editor with `stco`/`co64` patching |
| `src/avi.h/.c` | RIFF parser, tree builder, INFO editor |
| `src/mkv.h/.c` | EBML parser, SeekHead-indexed tree builder, in-place title editor with SegmentInfo relocation |
| `src/main.h/.c` | Console entry point, argument validation, dispatch |
| `src/gui_main.h/.c` | GUI entry point: window, menu, tree view, edit panel, file dialog, drag-and-drop |
| `res/` | Application icon, version-info resource script, GUI manifest |
| `tools/make_icon.ps1` | Regenerates the multi-resolution icon |
| `tests/gen_tests.ps1` | Generates minimal MP4/AVI/MKV fixtures |

## Coding standard

Barr-C derived: Yoda comparisons, Allman braces, `goto`-based cleanup, all variables initialized at
declaration, `#define`d constants for every magic number, at most 3 parameters per function
(context structs otherwise; the Win32 `WndProc` signature is the one API-mandated exception),
heap-only buffers, no unsafe string functions, comments only in headers as
`Summary:/Inputs:/Outputs:` blocks, and immediate command-line validation.

## Limitations

- Matroska editing covers the segment title only; editing Matroska `Tags` requires a remux and is
  intentionally out of scope.
- Fragmented MP4 and OpenDML multi-RIFF AVI files are view-only.
- Cover-art (`covr`) is displayed but not writable.
