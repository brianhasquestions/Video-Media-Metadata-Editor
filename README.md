# vmeta - Video Metadata Editor

A Windows application, written in C against the raw Win32 API (no C runtime), that views and
edits the metadata of common video containers. It builds as two executables from one shared
core: `vmeta.exe` (command line) and `vmetagui.exe` (GUI).

Supported containers:

| Format | View | Edit |
|---|---|---|
| MP4 / MOV (ISO Base Media) | Full box tree with decoded `ftyp`, `mvhd`, `tkhd`, `mdhd`, `hdlr` (with track-type labels), `stsd`, iTunes-style `ilst` tags (including composer, album artist, track/disc numbers, lyrics, cover art), and 3GP-style `udta` text boxes (`titl`, `dscp`, `auth`, `perf`, ..., UTF-8 or UTF-16) | Set/remove `ilst` tags (title, artist, album, year, comment, genre, encoder, description, copyright) |
| AVI (RIFF) | Full chunk tree with decoded `avih`, `strh`, `strf` (video and audio), `idx1`, and INFO tags | Set/remove RIFF INFO tags (same nine keys) |
| MKV / WebM (EBML) | Full element tree (EBML header, SegmentInfo, Tracks with track-type labels, Chapters, Tags, Attachments) with typed values; clusters are summarized | Set/remove the segment title, in place |

## Building

Requires Visual Studio with the C++ x64 toolset.

**Visual Studio:** open `VideoMetadataEditor.sln` and build. The solution holds two projects -
`VideoMetadataEditor` (vmeta.exe, console) and `VideoMetadataEditorGui` (vmetagui.exe, GUI) -
with x64 Debug and Release configurations (output in `build\Debug\` and `build\Release\`) and
sources organized into Source Files / Header Files filters. Both compile at `/W4` without the
C runtime (`/Zl`, `/GS-`, runtime checks and Just My Code disabled, `/NODEFAULTLIB`, custom
entry points `entry_main` / `entry_gui`).

**Command line:**

```
build.bat
```

The script locates MSVC through `vswhere` (or uses an already-initialized developer prompt) and
produces `build\vmeta.exe` and `build\vmetagui.exe`. Compilation uses `/W4` with size
optimization (`/O1`). The C runtime is not used: the console binary (~46 KB) depends only on
KERNEL32.dll and SHELL32.dll; the GUI binary (~50 KB) adds USER32, GDI32, COMCTL32, and COMDLG32.

## GUI usage

Run `vmetagui.exe` (optionally with a file path argument), use File > Open, or drag a video file
onto the window. The tree opens with a **"Metadata values (editable below)"** branch listing the
current value of every editable key (or "(not set)"), followed by the full header tree. Picking a
key in the bottom panel automatically fills the Value box with that key's current value, so you
can see and modify what is already there; press **Set** (or **Remove** to delete the key). The
tree and values reload automatically after every successful edit, and format-specific errors
(for example an MKV title that does not fit) appear in a message box. The command-line viewer
prints the same "Metadata values" summary above the tree. The GUI embeds `app.manifest` for modern
common-controls rendering and DPI awareness.

## Command-line usage

```
vmeta <file>                      view the full header/metadata tree
vmeta <file> --set <key>=<value>  set a metadata value (repeatable)
vmeta <file> --remove <key>       remove a metadata value (repeatable)
```

Keys: `title`, `artist`, `album`, `year`, `comment`, `genre`, `encoder`, `description`, `copyright`.

`description` maps to the MP4 `desc` atom / AVI `ISBJ` chunk; `copyright` maps to `cprt` / `ICOP` -
the same places VLC reads its Description and Copyright fields from. Embedded subtitle tracks are
shown in the tree (MKV `TrackEntry` with codec, language, and name; MP4 `trak` with a subtitle
handler). Note that an external subtitle file (a sidecar `.srt`) is never stored in the video
container - players find it by filename at play time.

Example:

```
vmeta movie.mp4 --set "title=My Movie" --set artist=Me --remove comment
```

## How editing works

**MP4** - the `moov` box is loaded into memory, the `udta`/`meta`/`ilst` path is located (or
created, including a correct `mdir` handler box), items are spliced in or out, and the file is
rewritten through a temporary copy that is atomically swapped in. When the `moov` box changes
size and sits ahead of `mdat`, every `stco`/`co64` chunk-offset table inside the new `moov` is
patched by the size delta so playback offsets stay valid. Fragmented files (`moof`/`mvex`) are
detected and refused rather than corrupted.

**AVI** - INFO edits never move stream data. If an existing `LIST INFO` sits in front of the
`movi` list it is converted to a `JUNK` chunk of identical size (so `idx1`/OpenDML offsets remain
valid) and the updated INFO list is appended at the end of the RIFF chunk; if it is already the
last chunk it is rewritten in place. The RIFF size field is updated and the rewrite goes through
an atomically-swapped temporary file. Multi-RIFF (OpenDML `AVIX`) files are refused for editing.

**MKV** - the `Title` element inside `SegmentInfo` is edited strictly in place: a shrinking title
is padded with a `Void` element or a widened EBML size field, and a growing title reuses `Void`
space inside `SegmentInfo` when available (the old slot is voided). Nothing in the file moves, so
cues and seek tables stay valid. If there is no room, the tool says so instead of rewriting the
file. A `CRC-32` element inside `SegmentInfo` is converted to `Void` on edit since its checksum
would no longer match.

All rewrites go to `<file>.vmtmp` first and replace the original only after every byte is
written, so a failed edit never leaves a half-written file.

## Testing

`tests\gen_tests.ps1` generates minimal but structurally valid `test.mp4`, `test.avi`, and
`test.mkv` files (including an `stco` that references real data, an INFO list ahead of `movi`,
and a `Void` element for title-growth testing):

```
powershell -ExecutionPolicy Bypass -File tests\gen_tests.ps1 -OutDir tests
build\vmeta.exe tests\test.mp4
```

## Source layout

| File | Purpose |
|---|---|
| `src/platform.h/.c` | Win32-only foundation: heap allocation, bounded string helpers, a growable wide-string builder (all value formatting), growable byte buffers with splicing, big/little-endian readers, chunked file I/O, console output (UTF-16 to a console, UTF-8 when redirected, capturable into a builder for the GUI) |
| `src/doc.h/.c` | Generic document tree (heap nodes with label text and children) built by the parsers, printed by the CLI, and displayed by the GUI tree view |
| `src/format.h/.c` | Container format detection shared by both front ends |
| `src/meta_keys.h/.c` | The user-facing key table mapping `title`/`artist`/... to MP4 `ilst` atoms and AVI INFO fourccs |
| `src/mp4.h/.c` | ISO Base Media box parser, tree builder, and `ilst` editor with `stco`/`co64` patching |
| `src/avi.h/.c` | RIFF chunk parser, tree builder, and INFO list editor |
| `src/mkv.h/.c` | EBML/Matroska element parser, tree builder, and in-place title editor |
| `src/main.h/.c` | Console entry point (`entry_main`, no CRT), argument validation, dispatch |
| `src/gui_main.h/.c` | GUI entry point (`entry_gui`, no CRT): main window, menu, tree view, metadata panel, file dialog, drag-and-drop |
| `res/` | Application icon (`app.ico`), resource script with version info (`app.rc`), and the GUI manifest (common controls v6, DPI awareness) |
| `tools/make_icon.ps1` | Regenerates `res/app.ico` (multi-resolution film-strip/play icon) |
| `tests/gen_tests.ps1` | Generates minimal MP4/AVI/MKV fixtures for exercising the viewer and editors |

## Coding standard

The code follows Barr-C conventions with these project rules: Yoda conditions
(`if (NULL == p)`), Allman braces, `goto`-based cleanup, all variables initialized at the top of
each function, heap-only buffers, named constants for all magic numbers, at most 3 parameters per
function (context structs otherwise), no unsafe string functions, comments only in headers using
the `Summary/Inputs/Outputs` block format, and `/W4`-clean compilation (verified with `/WX`).
