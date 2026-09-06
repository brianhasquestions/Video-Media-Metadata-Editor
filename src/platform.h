#ifndef PLATFORM_H
#define PLATFORM_H

#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>

#define MAKE_FOURCC(a, b, c, d) ((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b) << 8) | ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

#define PLATFORM_STRING_LENGTH_MAX (0x10000000u)
#define PLATFORM_ALLOC_LIMIT (0x40000000ull)
#define PLATFORM_BYTES_PER_KIB (1024ull)
#define PLATFORM_BYTES_PER_MIB (1048576ull)
#define PLATFORM_BYTES_PER_GIB (1073741824ull)
#define PLATFORM_DECIMAL_DIGITS_MAX (24u)
#define PLATFORM_HEX_DIGITS_MAX (16u)
#define PLATFORM_HEX_DIGITS_U16 (4u)
#define PLATFORM_HEX_DIGITS_U32 (8u)
#define PLATFORM_FOURCC_CHAR_COUNT (4u)
#define PLATFORM_IO_CHUNK_SIZE (1048576u)
#define PLATFORM_READ_LIMIT_PER_CALL (1073741824u)
#define PLATFORM_MIN_PRINTABLE_CHAR (0x20u)
#define PLATFORM_DELETE_CHAR (0x7Fu)
#define PLATFORM_GROWTH_FACTOR (2u)
#define PLATFORM_LIST_INITIAL_CAPACITY (8u)
#define PLATFORM_BUILDER_INITIAL_CAPACITY (64u)
#define PLATFORM_DECIMAL_BASE (10u)
#define PLATFORM_PERCENT_SCALE (100ull)
#define PLATFORM_TWO_DIGITS (2u)
#define PLATFORM_THREE_DIGITS (3u)
#define PLATFORM_YEAR_DIGITS (4u)
#define BITS_PER_BYTE (8u)
#define BITS_PER_U32 (32u)
#define BITS_PER_U64 (64u)
#define BYTE_MASK (0xFFu)
#define U32_MASK (0xFFFFFFFFu)
#define NIBBLE_BITS (4u)
#define NIBBLE_MASK (0xFu)
#define U16_SIZE (2u)
#define U24_SIZE (3u)
#define U32_SIZE (4u)
#define U64_SIZE (8u)
#define FILETIME_TICKS_PER_SECOND (10000000ull)
#define NANOSECONDS_PER_FILETIME_TICK (100)
#define SECONDS_1601_TO_1904 (9561628800ull)
#define SECONDS_1601_TO_2001 (12622780800ull)
#define MILLISECONDS_PER_SECOND (1000u)
#define SECONDS_PER_MINUTE (60u)
#define MINUTES_PER_HOUR (60u)

typedef struct
{
    uint8_t * p_data;
    uint64_t size;
} byte_span_t;

typedef struct
{
    uint8_t * p_data;
    uint64_t size;
    uint64_t capacity;
} byte_buffer_t;

typedef struct
{
    uint64_t offset;
    uint64_t remove_size;
    const uint8_t * p_insert_data;
    uint64_t insert_size;
} buffer_splice_t;

typedef struct
{
    HANDLE h_file;
    uint64_t size;
} file_t;

typedef struct
{
    file_t * p_source;
    file_t * p_target;
} file_copy_t;

typedef struct
{
    wchar_t * p_data;
    uint64_t length;
    uint64_t capacity;
} str_builder_t;

typedef struct
{
    wchar_t ** pp_paths;
    uint32_t count;
    uint32_t capacity;
} path_list_t;

/*
Summary: Initializes an empty growable wide-string builder.
Inputs: p_builder - builder to initialize.
Outputs: Returns true on success.
*/
bool sb_init(str_builder_t * p_builder);

/*
Summary: Frees the storage owned by a string builder and resets it.
Inputs: p_builder - builder to release; NULL is ignored.
Outputs: None.
*/
void sb_free(str_builder_t * p_builder);

/*
Summary: Clears a string builder to empty without releasing its storage.
Inputs: p_builder - builder to clear.
Outputs: None.
*/
void sb_reset(str_builder_t * p_builder);

/*
Summary: Appends a wide string to the builder.
Inputs: p_builder - target builder; p_text - text to append (NULL is ignored).
Outputs: Returns true on success.
*/
bool sb_text(str_builder_t * p_builder, const wchar_t * p_text);

/*
Summary: Appends an unsigned 64-bit value in decimal to the builder.
Inputs: p_builder - target builder; value - value to append.
Outputs: Returns true on success.
*/
bool sb_u64(str_builder_t * p_builder, uint64_t value);

/*
Summary: Appends an unsigned 64-bit value in decimal, left-padded with zeros to a minimum width.
Inputs: p_builder - target builder; value - value to append; min_digits - minimum digits to emit.
Outputs: Returns true on success.
*/
bool sb_u64_pad(str_builder_t * p_builder, uint64_t value, uint32_t min_digits);

/*
Summary: Appends a value in hexadecimal with a fixed digit count and 0x prefix to the builder.
Inputs: p_builder - target builder; value - value to append; digits - number of hex digits (1 to 16).
Outputs: Returns true on success.
*/
bool sb_hex(str_builder_t * p_builder, uint64_t value, uint32_t digits);

/*
Summary: Appends bytes as two uppercase hexadecimal digits each, without a prefix.
Inputs: p_builder - target builder; p_span - bytes to format; separator - character placed between bytes, or L'\0' for none.
Outputs: Returns true on success.
*/
bool sb_hex_bytes(str_builder_t * p_builder, const byte_span_t * p_span, wchar_t separator);

/*
Summary: Appends a four-character code as text, replacing non-printable bytes with '?'.
Inputs: p_builder - target builder; fourcc - code stored in file byte order (first byte in the low bits).
Outputs: Returns true on success.
*/
bool sb_fourcc(str_builder_t * p_builder, uint32_t fourcc);

/*
Summary: Appends a UTF-8 byte span as text to the builder.
Inputs: p_builder - target builder; p_span - UTF-8 bytes without terminator.
Outputs: Returns true on success.
*/
bool sb_utf8_span(str_builder_t * p_builder, const byte_span_t * p_span);

/*
Summary: Appends an ANSI (active code page) byte span as text to the builder.
Inputs: p_builder - target builder; p_span - ANSI bytes; an embedded terminator ends the text early.
Outputs: Returns true on success.
*/
bool sb_ansi_span(str_builder_t * p_builder, const byte_span_t * p_span);

/*
Summary: Appends a millisecond count as H:MM:SS.mmm to the builder.
Inputs: p_builder - target builder; milliseconds - duration to format.
Outputs: Returns true on success.
*/
bool sb_duration(str_builder_t * p_builder, uint64_t milliseconds);

/*
Summary: Appends a FILETIME tick count as "YYYY-MM-DD HH:MM:SS UTC" to the builder.
Inputs: p_builder - target builder; filetime_ticks - 100-nanosecond intervals since 1601-01-01; zero appends "(not set)".
Outputs: Returns true on success.
*/
bool sb_filetime(str_builder_t * p_builder, uint64_t filetime_ticks);

/*
Summary: Appends a human-readable byte size in parentheses, e.g. " (1.65 GB)", choosing GB, MB,
         or KB as appropriate. Appends nothing when byte_count is below min_bytes.
Inputs: p_builder - target builder; byte_count - size in bytes; min_bytes - smallest size that
        produces output (pass PLATFORM_BYTES_PER_KIB to annotate everything above 1 KB).
Outputs: Returns true on success (including the append-nothing case).
*/
bool sb_bytes_paren(str_builder_t * p_builder, uint64_t byte_count, uint64_t min_bytes);

/*
Summary: Appends a single character to the builder.
Inputs: p_builder - target builder; character - character to append.
Outputs: Returns true on success.
*/
bool sb_char(str_builder_t * p_builder, wchar_t character);

/*
Summary: Appends a byte span as text, decoding it as UTF-8 when the bytes form valid UTF-8 and
         as ANSI (active code page) otherwise. An embedded terminator ends the text early.
Inputs: p_builder - target builder; p_span - text bytes of unknown encoding.
Outputs: Returns true on success.
*/
bool sb_text_span_auto(str_builder_t * p_builder, const byte_span_t * p_span);

/*
Summary: Appends a wide string as a double-quoted JSON string literal with escapes applied.
Inputs: p_builder - target builder; p_text - text to quote; NULL appends the JSON null literal.
Outputs: Returns true on success.
*/
bool sb_json_string(str_builder_t * p_builder, const wchar_t * p_text);

/*
Summary: Detaches the built string from the builder, leaving the builder empty for reuse.
Inputs: p_builder - builder to take from.
Outputs: Returns a heap string owned by the caller (an empty heap string when nothing was built), or NULL on allocation failure.
*/
wchar_t * sb_take(str_builder_t * p_builder);

/*
Summary: Redirects all console output into the given string builder until con_capture_end is called.
Inputs: p_builder - builder that receives subsequent console output.
Outputs: None.
*/
void con_capture_begin(str_builder_t * p_builder);

/*
Summary: Stops redirecting console output into a capture builder.
Inputs: None.
Outputs: None.
*/
void con_capture_end(void);

/*
Summary: Allocates a zero-initialized block of memory from the process heap.
Inputs: size - number of bytes to allocate; zero is rejected.
Outputs: Returns a pointer to the new block, or NULL on failure.
*/
void * mem_alloc(uint64_t size);

/*
Summary: Grows or shrinks a heap block previously returned by mem_alloc, preserving contents and zeroing new bytes.
Inputs: p_block - existing block or NULL; new_size - requested size in bytes.
Outputs: Returns a pointer to the resized block, or NULL on failure (original block remains valid).
*/
void * mem_realloc(void * p_block, uint64_t new_size);

/*
Summary: Releases a heap block previously returned by mem_alloc or mem_realloc.
Inputs: p_block - block to free; NULL is ignored.
Outputs: None.
*/
void mem_free(void * p_block);

/*
Summary: Copies bytes between buffers; the regions are permitted to overlap in either direction.
Inputs: p_dest - destination buffer; p_source - source buffer; count - number of bytes to copy.
Outputs: None.
*/
void mem_copy(void * p_dest, const void * p_source, uint64_t count);

/*
Summary: Fills a buffer with zero bytes.
Inputs: p_dest - buffer to clear; count - number of bytes to clear.
Outputs: None.
*/
void mem_zero(void * p_dest, uint64_t count);

/*
Summary: Returns the character count of a wide string, bounded by PLATFORM_STRING_LENGTH_MAX.
Inputs: p_text - wide string; NULL is treated as empty.
Outputs: Returns the number of characters before the terminator.
*/
uint64_t str_length(const wchar_t * p_text);

/*
Summary: Compares two wide strings for exact equality.
Inputs: p_first - first string; p_second - second string.
Outputs: Returns true when both are non-NULL and identical.
*/
bool str_equals(const wchar_t * p_first, const wchar_t * p_second);

/*
Summary: Compares two wide strings for equality, ignoring ASCII case.
Inputs: p_first - first string; p_second - second string.
Outputs: Returns true when both are non-NULL and equal ignoring case of A-Z.
*/
bool str_iequals(const wchar_t * p_first, const wchar_t * p_second);

/*
Summary: Locates the first occurrence of a character in a wide string.
Inputs: p_text - string to search; character - character to find.
Outputs: Returns a pointer to the first match, or NULL when absent.
*/
const wchar_t * str_find_char(const wchar_t * p_text, wchar_t character);

/*
Summary: Allocates a heap copy of a wide string.
Inputs: p_text - string to duplicate.
Outputs: Returns a new heap string, or NULL on failure.
*/
wchar_t * str_duplicate(const wchar_t * p_text);

/*
Summary: Allocates a heap copy of the first count characters of a wide string, adding a terminator.
Inputs: p_start - start of the range; count - number of characters to copy.
Outputs: Returns a new heap string, or NULL on failure.
*/
wchar_t * str_duplicate_range(const wchar_t * p_start, uint64_t count);

/*
Summary: Allocates a heap string holding the concatenation of two wide strings.
Inputs: p_first - left part; p_second - right part.
Outputs: Returns a new heap string, or NULL on failure.
*/
wchar_t * str_concat(const wchar_t * p_first, const wchar_t * p_second);

/*
Summary: Parses a wide string consisting solely of decimal digits into an unsigned value.
Inputs: p_text - digits to parse; p_value - receives the parsed value.
Outputs: Returns true when the whole string was digits and the value fits in 64 bits.
*/
bool str_parse_u64(const wchar_t * p_text, uint64_t * p_value);

/*
Summary: Tests whether a byte span is well-formed UTF-8 (rejecting overlong forms and surrogates).
Inputs: p_span - bytes to check; a terminator byte ends the checked range.
Outputs: Returns true when the bytes decode as UTF-8 (an empty span is valid).
*/
bool utf8_is_valid(const byte_span_t * p_span);

/*
Summary: Converts a wide string to a heap-allocated UTF-8 byte span without a terminator.
Inputs: p_text - wide string to convert; p_out - receives the allocated span (empty string yields size zero and NULL data).
Outputs: Returns true on success; caller frees p_out->p_data with mem_free.
*/
bool wide_to_utf8(const wchar_t * p_text, byte_span_t * p_out);

/*
Summary: Converts a wide string to a heap-allocated ANSI (active code page) byte span without a terminator.
Inputs: p_text - wide string to convert; p_out - receives the allocated span.
Outputs: Returns true on success; caller frees p_out->p_data with mem_free.
*/
bool wide_to_ansi(const wchar_t * p_text, byte_span_t * p_out);

/*
Summary: Allocates the data pointer of a span with the requested size.
Inputs: p_span - span to populate; size - number of bytes to allocate.
Outputs: Returns true on success.
*/
bool span_alloc(byte_span_t * p_span, uint64_t size);

/*
Summary: Frees the data pointer of a span and resets it to empty.
Inputs: p_span - span to release; NULL is ignored.
Outputs: None.
*/
void span_free(byte_span_t * p_span);

/*
Summary: Initializes a growable byte buffer with an initial capacity.
Inputs: p_buffer - buffer to initialize; initial_capacity - starting capacity in bytes (zero allowed).
Outputs: Returns true on success.
*/
bool buf_init(byte_buffer_t * p_buffer, uint64_t initial_capacity);

/*
Summary: Frees the storage owned by a byte buffer and resets it.
Inputs: p_buffer - buffer to release; NULL is ignored.
Outputs: None.
*/
void buf_free(byte_buffer_t * p_buffer);

/*
Summary: Appends bytes to the end of a byte buffer, growing it as needed.
Inputs: p_buffer - target buffer; p_data - bytes to append; size - number of bytes.
Outputs: Returns true on success.
*/
bool buf_append(byte_buffer_t * p_buffer, const void * p_data, uint64_t size);

/*
Summary: Removes a range from a byte buffer and inserts replacement bytes at the same offset.
Inputs: p_buffer - target buffer; p_splice - describes the offset, removal size, and insertion bytes.
Outputs: Returns true on success; on failure the buffer is unchanged.
*/
bool buf_splice(byte_buffer_t * p_buffer, const buffer_splice_t * p_splice);

/*
Summary: Reads a 16-bit little-endian value from memory.
Inputs: p_data - pointer to at least 2 readable bytes.
Outputs: Returns the decoded value.
*/
uint16_t le_read_u16(const uint8_t * p_data);

/*
Summary: Reads a 32-bit little-endian value from memory.
Inputs: p_data - pointer to at least 4 readable bytes.
Outputs: Returns the decoded value.
*/
uint32_t le_read_u32(const uint8_t * p_data);

/*
Summary: Writes a 32-bit value to memory in little-endian order.
Inputs: p_data - pointer to at least 4 writable bytes; value - value to store.
Outputs: None.
*/
void le_write_u32(uint8_t * p_data, uint32_t value);

/*
Summary: Writes a 16-bit value to memory in little-endian order.
Inputs: p_data - pointer to at least 2 writable bytes; value - value to store.
Outputs: None.
*/
void le_write_u16(uint8_t * p_data, uint16_t value);

/*
Summary: Reads a 16-bit big-endian value from memory.
Inputs: p_data - pointer to at least 2 readable bytes.
Outputs: Returns the decoded value.
*/
uint16_t be_read_u16(const uint8_t * p_data);

/*
Summary: Writes a 16-bit value to memory in big-endian order.
Inputs: p_data - pointer to at least 2 writable bytes; value - value to store.
Outputs: None.
*/
void be_write_u16(uint8_t * p_data, uint16_t value);

/*
Summary: Reads a 24-bit big-endian value from memory.
Inputs: p_data - pointer to at least 3 readable bytes.
Outputs: Returns the decoded value.
*/
uint32_t be_read_u24(const uint8_t * p_data);

/*
Summary: Writes the low 24 bits of a value to memory in big-endian order.
Inputs: p_data - pointer to at least 3 writable bytes; value - value to store (high byte ignored).
Outputs: None.
*/
void be_write_u24(uint8_t * p_data, uint32_t value);

/*
Summary: Reads a 32-bit big-endian value from memory.
Inputs: p_data - pointer to at least 4 readable bytes.
Outputs: Returns the decoded value.
*/
uint32_t be_read_u32(const uint8_t * p_data);

/*
Summary: Reads a 64-bit big-endian value from memory.
Inputs: p_data - pointer to at least 8 readable bytes.
Outputs: Returns the decoded value.
*/
uint64_t be_read_u64(const uint8_t * p_data);

/*
Summary: Writes a 32-bit value to memory in big-endian order.
Inputs: p_data - pointer to at least 4 writable bytes; value - value to store.
Outputs: None.
*/
void be_write_u32(uint8_t * p_data, uint32_t value);

/*
Summary: Writes a 64-bit value to memory in big-endian order.
Inputs: p_data - pointer to at least 8 writable bytes; value - value to store.
Outputs: None.
*/
void be_write_u64(uint8_t * p_data, uint64_t value);

/*
Summary: Reinterprets 32 bits as an IEEE-754 single and widens it to double.
Inputs: bits - raw single-precision bit pattern.
Outputs: Returns the numeric value as a double.
*/
double f32_from_bits(uint32_t bits);

/*
Summary: Reinterprets 64 bits as an IEEE-754 double.
Inputs: bits - raw double-precision bit pattern.
Outputs: Returns the numeric value.
*/
double f64_from_bits(uint64_t bits);

/*
Summary: Opens an existing file for reading, optionally with write access.
Inputs: p_path - file path; writable - true to request write access; p_file - receives the handle and size.
Outputs: Returns true on success; caller closes with file_close.
*/
bool file_open(const wchar_t * p_path, bool writable, file_t * p_file);

/*
Summary: Creates or truncates a file for writing.
Inputs: p_path - file path; p_file - receives the handle (size starts at zero).
Outputs: Returns true on success; caller closes with file_close.
*/
bool file_create(const wchar_t * p_path, file_t * p_file);

/*
Summary: Closes a file handle and resets the structure.
Inputs: p_file - file to close; NULL or an already-closed file is ignored.
Outputs: None.
*/
void file_close(file_t * p_file);

/*
Summary: Reads exactly p_span->size bytes from an absolute file offset into p_span->p_data.
Inputs: p_file - open file; offset - absolute byte offset; p_span - destination buffer and required byte count.
Outputs: Returns true when every requested byte was read.
*/
bool file_read_at(file_t * p_file, uint64_t offset, byte_span_t * p_span);

/*
Summary: Writes exactly p_span->size bytes to an absolute file offset.
Inputs: p_file - open writable file; offset - absolute byte offset; p_span - source bytes.
Outputs: Returns true when every byte was written.
*/
bool file_write_at(file_t * p_file, uint64_t offset, const byte_span_t * p_span);

/*
Summary: Appends bytes at the current end of a writable file.
Inputs: p_file - open writable file; p_span - source bytes.
Outputs: Returns true when every byte was written; p_file->size is advanced.
*/
bool file_append(file_t * p_file, const byte_span_t * p_span);

/*
Summary: Streams a byte range from the source file to the end of the target file using a heap chunk buffer.
Inputs: p_copy - source and target file pair; offset - absolute source offset; length - number of bytes to copy.
Outputs: Returns true when the whole range was copied.
*/
bool file_copy_range(file_copy_t * p_copy, uint64_t offset, uint64_t length);

/*
Summary: Truncates or extends an open writable file to the given size and updates p_file->size.
Inputs: p_file - open writable file; new_size - new length in bytes.
Outputs: Returns true on success.
*/
bool file_truncate(file_t * p_file, uint64_t new_size);

/*
Summary: Reads an entire file into a newly allocated span.
Inputs: p_path - file path; max_size - largest accepted file size in bytes; p_out - receives the bytes.
Outputs: Returns true on success; caller frees with span_free. Fails when the file exceeds max_size.
*/
bool file_read_whole(const wchar_t * p_path, uint64_t max_size, byte_span_t * p_out);

/*
Summary: Replaces the destination file with the temporary file, preserving the destination's
         attributes, security descriptor, and creation time where the file system allows.
Inputs: p_temp_path - path of the fully-written temporary file; p_final_path - path to replace;
        keep_backup - true to keep the previous contents as "<final path>.bak".
Outputs: Returns true on success.
*/
bool file_replace(const wchar_t * p_temp_path, const wchar_t * p_final_path, bool keep_backup);

/*
Summary: Copies a file to "<path>.bak" before an in-place edit, replacing any older backup.
Inputs: p_path - file to back up.
Outputs: Returns true on success.
*/
bool file_make_backup(const wchar_t * p_path);

/*
Summary: Appends every file matching a path (which may contain * and ? wildcards in its final
         component) to a path list. A path without wildcards is appended unchanged.
Inputs: p_pattern - literal path or wildcard pattern; p_list - list that receives heap path strings.
Outputs: Returns true when at least one path was appended.
*/
bool path_list_expand(const wchar_t * p_pattern, path_list_t * p_list);

/*
Summary: Releases every path owned by a path list and resets it to empty.
Inputs: p_list - list to release; NULL is ignored.
Outputs: None.
*/
void path_list_free(path_list_t * p_list);

/*
Summary: Initializes console output; detects whether stdout is a real console or a redirected handle.
Inputs: None.
Outputs: None.
*/
void con_init(void);

/*
Summary: Writes a wide string to standard output (UTF-16 to a console, UTF-8 when redirected).
Inputs: p_text - text to write; NULL is ignored.
Outputs: None.
*/
void con_write(const wchar_t * p_text);

/*
Summary: Writes a wide string followed by a line break to standard output.
Inputs: p_text - text to write; NULL writes only the line break.
Outputs: None.
*/
void con_write_line(const wchar_t * p_text);

/*
Summary: Writes an unsigned 64-bit value in decimal to standard output.
Inputs: value - value to print.
Outputs: None.
*/
void con_write_u64(uint64_t value);

/*
Summary: Writes an unsigned 64-bit value in decimal, left-padded with zeros to a minimum width.
Inputs: value - value to print; min_digits - minimum number of digits to emit.
Outputs: None.
*/
void con_write_u64_pad(uint64_t value, uint32_t min_digits);

/*
Summary: Writes a value in hexadecimal with a fixed digit count and 0x prefix to standard output.
Inputs: value - value to print; digits - number of hex digits (1 to 16).
Outputs: None.
*/
void con_write_hex(uint64_t value, uint32_t digits);

/*
Summary: Writes a four-character code as text, replacing non-printable bytes with '?'.
Inputs: fourcc - code stored in file byte order (first byte in the low bits).
Outputs: None.
*/
void con_write_fourcc(uint32_t fourcc);

/*
Summary: Writes two spaces of indentation per depth level to standard output.
Inputs: depth - nesting depth.
Outputs: None.
*/
void con_write_indent(uint32_t depth);

/*
Summary: Writes a UTF-8 byte span as text to standard output.
Inputs: p_span - UTF-8 bytes without terminator.
Outputs: None.
*/
void con_write_utf8_span(const byte_span_t * p_span);

/*
Summary: Writes an ANSI (active code page) byte span as text to standard output.
Inputs: p_span - ANSI bytes; an embedded terminator ends the text early.
Outputs: None.
*/
void con_write_ansi_span(const byte_span_t * p_span);

/*
Summary: Writes a millisecond count as H:MM:SS.mmm to standard output.
Inputs: milliseconds - duration to format.
Outputs: None.
*/
void con_write_duration(uint64_t milliseconds);

/*
Summary: Writes a FILETIME tick count as "YYYY-MM-DD HH:MM:SS UTC" to standard output.
Inputs: filetime_ticks - 100-nanosecond intervals since 1601-01-01; zero prints "(not set)".
Outputs: None.
*/
void con_write_filetime(uint64_t filetime_ticks);

/*
Summary: Converts seconds since 1904-01-01 (MP4 epoch) to FILETIME ticks.
Inputs: seconds - MP4 timestamp.
Outputs: Returns the FILETIME tick count.
*/
uint64_t time_1904_to_filetime(uint64_t seconds);

/*
Summary: Converts nanoseconds since 2001-01-01 (Matroska epoch) to FILETIME ticks.
Inputs: nanoseconds - signed Matroska timestamp.
Outputs: Returns the FILETIME tick count, or zero when the result would precede 1601.
*/
uint64_t time_2001_ns_to_filetime(int64_t nanoseconds);

#endif
