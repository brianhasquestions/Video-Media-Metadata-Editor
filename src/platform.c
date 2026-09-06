#include "platform.h"
#include <intrin.h>

/* Required by the MSVC linker when floating point is used without the CRT. */
int _fltused = 1;

#define UTF8_ASCII_LIMIT (0x80u)
#define UTF8_LEAD2_MIN (0xC2u)
#define UTF8_LEAD2_MAX (0xDFu)
#define UTF8_LEAD3_MIN (0xE0u)
#define UTF8_LEAD3_MAX (0xEFu)
#define UTF8_LEAD4_MIN (0xF0u)
#define UTF8_LEAD4_MAX (0xF4u)
#define UTF8_SEQUENCE_1 (1u)
#define UTF8_SEQUENCE_2 (2u)
#define UTF8_SEQUENCE_3 (3u)
#define UTF8_SEQUENCE_4 (4u)
#define UTF8_CONTINUATION_MASK (0xC0u)
#define UTF8_CONTINUATION_VALUE (0x80u)
#define UTF8_CONTINUATION_BITS (6u)
#define UTF8_CONTINUATION_DATA_MASK (0x3Fu)
#define UTF8_MIN_3BYTE (0x800u)
#define UTF8_MIN_4BYTE (0x10000u)
#define UTF8_SURROGATE_MIN (0xD800u)
#define UTF8_SURROGATE_MAX (0xDFFFu)
#define UNICODE_CODE_POINT_MAX (0x10FFFFu)
#define JSON_CONTROL_ESCAPE_PREFIX L"\\u00"

static HANDLE g_h_output = NULL;
static bool g_output_is_console = false;
static str_builder_t * g_p_capture = NULL;
static const wchar_t g_hex_digits[] = L"0123456789ABCDEF";

/* The compiler emits calls to memset/memcpy for struct initialization even
   without the CRT, so minimal rep-string implementations are provided. */
#pragma function(memset)
void * __cdecl memset(void * p_dest, int value, size_t count)
{
    __stosb((unsigned char *)p_dest, (unsigned char)value, count);

    return p_dest;
}

#pragma function(memcpy)
void * __cdecl memcpy(void * p_dest, const void * p_source, size_t count)
{
    __movsb((unsigned char *)p_dest, (const unsigned char *)p_source, count);

    return p_dest;
}

void * mem_alloc(uint64_t size)
{
    void * p_block = NULL;

    if (0u == size)
    {
        goto cleanup;
    }
    p_block = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)size);

cleanup:

    return p_block;
}

void * mem_realloc(void * p_block, uint64_t new_size)
{
    void * p_result = NULL;

    if (NULL == p_block)
    {
        p_result = mem_alloc(new_size);
        goto cleanup;
    }
    if (0u == new_size)
    {
        goto cleanup;
    }
    p_result = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, p_block, (SIZE_T)new_size);

cleanup:

    return p_result;
}

void mem_free(void * p_block)
{
    if (NULL != p_block)
    {
        HeapFree(GetProcessHeap(), 0u, p_block);
    }
}

void mem_copy(void * p_dest, const void * p_source, uint64_t count)
{
    volatile uint8_t * p_dest_bytes = NULL;
    const uint8_t * p_source_bytes = NULL;
    uint64_t index = 0u;

    if ((NULL == p_dest) || (NULL == p_source) || (0u == count) || (p_dest == p_source))
    {
        return;
    }
    if ((const uint8_t *)p_dest < (const uint8_t *)p_source)
    {
        __movsb((unsigned char *)p_dest, (const unsigned char *)p_source, (size_t)count);

        return;
    }
    p_dest_bytes = (volatile uint8_t *)p_dest;
    p_source_bytes = (const uint8_t *)p_source;
    index = count;
    while (0u != index)
    {
        index--;
        p_dest_bytes[index] = p_source_bytes[index];
    }
}

void mem_zero(void * p_dest, uint64_t count)
{
    if ((NULL != p_dest) && (0u != count))
    {
        __stosb((unsigned char *)p_dest, 0u, (size_t)count);
    }
}

uint64_t str_length(const wchar_t * p_text)
{
    uint64_t length = 0u;

    if (NULL == p_text)
    {
        goto cleanup;
    }
    while ((PLATFORM_STRING_LENGTH_MAX > length) && (L'\0' != p_text[length]))
    {
        length++;
    }

cleanup:

    return length;
}

bool str_equals(const wchar_t * p_first, const wchar_t * p_second)
{
    bool equal = false;
    uint64_t index = 0u;

    if ((NULL == p_first) || (NULL == p_second))
    {
        goto cleanup;
    }
    while ((p_first[index] == p_second[index]) && (L'\0' != p_first[index]))
    {
        index++;
    }
    equal = (p_first[index] == p_second[index]);

cleanup:

    return equal;
}

static wchar_t str_to_lower_char(wchar_t character)
{
    wchar_t result = character;

    if ((L'A' <= character) && (L'Z' >= character))
    {
        result = (wchar_t)(character + (L'a' - L'A'));
    }

    return result;
}

bool str_iequals(const wchar_t * p_first, const wchar_t * p_second)
{
    bool equal = false;
    uint64_t index = 0u;
    wchar_t left = L'\0';
    wchar_t right = L'\0';

    if ((NULL == p_first) || (NULL == p_second))
    {
        goto cleanup;
    }
    for (;;)
    {
        left = str_to_lower_char(p_first[index]);
        right = str_to_lower_char(p_second[index]);
        if (left != right)
        {
            goto cleanup;
        }
        if (L'\0' == left)
        {
            break;
        }
        index++;
    }
    equal = true;

cleanup:

    return equal;
}

const wchar_t * str_find_char(const wchar_t * p_text, wchar_t character)
{
    const wchar_t * p_found = NULL;
    uint64_t index = 0u;

    if (NULL == p_text)
    {
        goto cleanup;
    }
    while (L'\0' != p_text[index])
    {
        if (character == p_text[index])
        {
            p_found = &p_text[index];
            goto cleanup;
        }
        index++;
    }

cleanup:

    return p_found;
}

wchar_t * str_duplicate(const wchar_t * p_text)
{
    wchar_t * p_copy = NULL;
    uint64_t length = 0u;

    if (NULL == p_text)
    {
        goto cleanup;
    }
    length = str_length(p_text);
    p_copy = (wchar_t *)mem_alloc((length + 1u) * sizeof(wchar_t));
    if (NULL == p_copy)
    {
        goto cleanup;
    }
    mem_copy(p_copy, p_text, length * sizeof(wchar_t));
    p_copy[length] = L'\0';

cleanup:

    return p_copy;
}

wchar_t * str_duplicate_range(const wchar_t * p_start, uint64_t count)
{
    wchar_t * p_copy = NULL;

    if (NULL == p_start)
    {
        goto cleanup;
    }
    p_copy = (wchar_t *)mem_alloc((count + 1u) * sizeof(wchar_t));
    if (NULL == p_copy)
    {
        goto cleanup;
    }
    mem_copy(p_copy, p_start, count * sizeof(wchar_t));
    p_copy[count] = L'\0';

cleanup:

    return p_copy;
}

wchar_t * str_concat(const wchar_t * p_first, const wchar_t * p_second)
{
    wchar_t * p_result = NULL;
    uint64_t first_length = 0u;
    uint64_t second_length = 0u;

    first_length = str_length(p_first);
    second_length = str_length(p_second);
    p_result = (wchar_t *)mem_alloc((first_length + second_length + 1u) * sizeof(wchar_t));
    if (NULL == p_result)
    {
        goto cleanup;
    }
    mem_copy(p_result, p_first, first_length * sizeof(wchar_t));
    mem_copy(&p_result[first_length], p_second, second_length * sizeof(wchar_t));
    p_result[first_length + second_length] = L'\0';

cleanup:

    return p_result;
}

static bool wide_to_codepage(UINT code_page, const wchar_t * p_text, byte_span_t * p_out)
{
    bool ok = false;
    int needed = 0;
    int written = 0;
    uint64_t length = 0u;

    if ((NULL == p_text) || (NULL == p_out))
    {
        goto cleanup;
    }
    p_out->p_data = NULL;
    p_out->size = 0u;
    length = str_length(p_text);
    if (0u == length)
    {
        ok = true;
        goto cleanup;
    }
    needed = WideCharToMultiByte(code_page, 0u, p_text, (int)length, NULL, 0, NULL, NULL);
    if (0 >= needed)
    {
        goto cleanup;
    }
    p_out->p_data = (uint8_t *)mem_alloc((uint64_t)needed);
    if (NULL == p_out->p_data)
    {
        goto cleanup;
    }
    written = WideCharToMultiByte(code_page, 0u, p_text, (int)length, (char *)p_out->p_data, needed, NULL, NULL);
    if (needed != written)
    {
        span_free(p_out);
        goto cleanup;
    }
    p_out->size = (uint64_t)needed;
    ok = true;

cleanup:

    return ok;
}

bool wide_to_utf8(const wchar_t * p_text, byte_span_t * p_out)
{
    bool ok = false;

    ok = wide_to_codepage(CP_UTF8, p_text, p_out);

    return ok;
}

bool wide_to_ansi(const wchar_t * p_text, byte_span_t * p_out)
{
    bool ok = false;

    ok = wide_to_codepage(CP_ACP, p_text, p_out);

    return ok;
}

bool str_parse_u64(const wchar_t * p_text, uint64_t * p_value)
{
    bool ok = false;
    uint64_t value = 0u;
    uint64_t index = 0u;
    uint64_t digit = 0u;

    if ((NULL == p_text) || (NULL == p_value) || (L'\0' == p_text[0]))
    {
        goto cleanup;
    }
    while (L'\0' != p_text[index])
    {
        if ((L'0' > p_text[index]) || (L'9' < p_text[index]))
        {
            goto cleanup;
        }
        digit = (uint64_t)(p_text[index] - L'0');
        if (value > ((UINT64_MAX - digit) / PLATFORM_DECIMAL_BASE))
        {
            goto cleanup;
        }
        value = (value * PLATFORM_DECIMAL_BASE) + digit;
        index++;
    }
    *p_value = value;
    ok = true;

cleanup:

    return ok;
}

static uint32_t utf8_sequence_length(uint8_t lead)
{
    uint32_t length = 0u;

    if (UTF8_ASCII_LIMIT > lead)
    {
        length = UTF8_SEQUENCE_1;
    }
    else if ((UTF8_LEAD2_MIN <= lead) && (UTF8_LEAD2_MAX >= lead))
    {
        length = UTF8_SEQUENCE_2;
    }
    else if ((UTF8_LEAD3_MIN <= lead) && (UTF8_LEAD3_MAX >= lead))
    {
        length = UTF8_SEQUENCE_3;
    }
    else if ((UTF8_LEAD4_MIN <= lead) && (UTF8_LEAD4_MAX >= lead))
    {
        length = UTF8_SEQUENCE_4;
    }
    else
    {
        length = 0u;
    }

    return length;
}

bool utf8_is_valid(const byte_span_t * p_span)
{
    bool valid = false;
    uint64_t index = 0u;
    uint32_t length = 0u;
    uint32_t follow = 0u;
    uint32_t code_point = 0u;

    if (NULL == p_span)
    {
        goto cleanup;
    }
    while ((index < p_span->size) && (0u != p_span->p_data[index]))
    {
        length = utf8_sequence_length(p_span->p_data[index]);
        if (0u == length)
        {
            goto cleanup;
        }
        if ((index + length) > p_span->size)
        {
            goto cleanup;
        }
        code_point = (UTF8_SEQUENCE_1 == length) ? p_span->p_data[index] : (uint32_t)(p_span->p_data[index] & (BYTE_MASK >> (length + 1u)));
        for (follow = 1u; follow < length; follow++)
        {
            if (UTF8_CONTINUATION_VALUE != (p_span->p_data[index + follow] & UTF8_CONTINUATION_MASK))
            {
                goto cleanup;
            }
            code_point = (code_point << UTF8_CONTINUATION_BITS) | (uint32_t)(p_span->p_data[index + follow] & UTF8_CONTINUATION_DATA_MASK);
        }
        if ((UTF8_SEQUENCE_3 == length) && ((UTF8_MIN_3BYTE > code_point) || ((UTF8_SURROGATE_MIN <= code_point) && (UTF8_SURROGATE_MAX >= code_point))))
        {
            goto cleanup;
        }
        if ((UTF8_SEQUENCE_4 == length) && ((UTF8_MIN_4BYTE > code_point) || (UNICODE_CODE_POINT_MAX < code_point)))
        {
            goto cleanup;
        }
        index += length;
    }
    valid = true;

cleanup:

    return valid;
}

bool span_alloc(byte_span_t * p_span, uint64_t size)
{
    bool ok = false;

    if (NULL == p_span)
    {
        goto cleanup;
    }
    p_span->p_data = (uint8_t *)mem_alloc(size);
    if (NULL == p_span->p_data)
    {
        goto cleanup;
    }
    p_span->size = size;
    ok = true;

cleanup:

    return ok;
}

void span_free(byte_span_t * p_span)
{
    if (NULL != p_span)
    {
        mem_free(p_span->p_data);
        p_span->p_data = NULL;
        p_span->size = 0u;
    }
}

bool buf_init(byte_buffer_t * p_buffer, uint64_t initial_capacity)
{
    bool ok = false;

    if (NULL == p_buffer)
    {
        goto cleanup;
    }
    p_buffer->p_data = NULL;
    p_buffer->size = 0u;
    p_buffer->capacity = 0u;
    if (0u != initial_capacity)
    {
        p_buffer->p_data = (uint8_t *)mem_alloc(initial_capacity);
        if (NULL == p_buffer->p_data)
        {
            goto cleanup;
        }
        p_buffer->capacity = initial_capacity;
    }
    ok = true;

cleanup:

    return ok;
}

void buf_free(byte_buffer_t * p_buffer)
{
    if (NULL != p_buffer)
    {
        mem_free(p_buffer->p_data);
        p_buffer->p_data = NULL;
        p_buffer->size = 0u;
        p_buffer->capacity = 0u;
    }
}

static bool buf_reserve(byte_buffer_t * p_buffer, uint64_t needed_capacity)
{
    bool ok = false;
    uint64_t new_capacity = 0u;
    uint8_t * p_new_data = NULL;

    if (needed_capacity <= p_buffer->capacity)
    {
        ok = true;
        goto cleanup;
    }
    if (PLATFORM_ALLOC_LIMIT < needed_capacity)
    {
        goto cleanup;
    }
    new_capacity = (0u == p_buffer->capacity) ? PLATFORM_BUILDER_INITIAL_CAPACITY : p_buffer->capacity;
    while (new_capacity < needed_capacity)
    {
        new_capacity *= PLATFORM_GROWTH_FACTOR;
    }
    p_new_data = (uint8_t *)mem_realloc(p_buffer->p_data, new_capacity);
    if (NULL == p_new_data)
    {
        goto cleanup;
    }
    p_buffer->p_data = p_new_data;
    p_buffer->capacity = new_capacity;
    ok = true;

cleanup:

    return ok;
}

bool buf_append(byte_buffer_t * p_buffer, const void * p_data, uint64_t size)
{
    bool ok = false;

    if ((NULL == p_buffer) || ((NULL == p_data) && (0u != size)))
    {
        goto cleanup;
    }
    if (0u == size)
    {
        ok = true;
        goto cleanup;
    }
    if (false == buf_reserve(p_buffer, p_buffer->size + size))
    {
        goto cleanup;
    }
    mem_copy(&p_buffer->p_data[p_buffer->size], p_data, size);
    p_buffer->size += size;
    ok = true;

cleanup:

    return ok;
}

bool buf_splice(byte_buffer_t * p_buffer, const buffer_splice_t * p_splice)
{
    bool ok = false;
    uint64_t tail_size = 0u;
    uint64_t new_size = 0u;

    if ((NULL == p_buffer) || (NULL == p_splice))
    {
        goto cleanup;
    }
    if ((p_splice->offset > p_buffer->size) || (p_splice->remove_size > (p_buffer->size - p_splice->offset)))
    {
        goto cleanup;
    }
    tail_size = p_buffer->size - p_splice->offset - p_splice->remove_size;
    new_size = p_buffer->size - p_splice->remove_size + p_splice->insert_size;
    if (false == buf_reserve(p_buffer, new_size))
    {
        goto cleanup;
    }
    mem_copy(&p_buffer->p_data[p_splice->offset + p_splice->insert_size], &p_buffer->p_data[p_splice->offset + p_splice->remove_size], tail_size);
    if (0u != p_splice->insert_size)
    {
        mem_copy(&p_buffer->p_data[p_splice->offset], p_splice->p_insert_data, p_splice->insert_size);
    }
    p_buffer->size = new_size;
    ok = true;

cleanup:

    return ok;
}

static uint64_t read_little_endian(const uint8_t * p_data, uint32_t byte_count)
{
    uint64_t value = 0u;
    uint32_t index = 0u;

    for (index = 0u; index < byte_count; index++)
    {
        value |= (uint64_t)p_data[index] << (BITS_PER_BYTE * index);
    }

    return value;
}

static uint64_t read_big_endian(const uint8_t * p_data, uint32_t byte_count)
{
    uint64_t value = 0u;
    uint32_t index = 0u;

    for (index = 0u; index < byte_count; index++)
    {
        value = (value << BITS_PER_BYTE) | (uint64_t)p_data[index];
    }

    return value;
}

static void write_little_endian(uint8_t * p_data, uint64_t value, uint32_t byte_count)
{
    uint32_t index = 0u;

    for (index = 0u; index < byte_count; index++)
    {
        p_data[index] = (uint8_t)((value >> (BITS_PER_BYTE * index)) & BYTE_MASK);
    }
}

static void write_big_endian(uint8_t * p_data, uint64_t value, uint32_t byte_count)
{
    uint32_t index = 0u;

    for (index = 0u; index < byte_count; index++)
    {
        p_data[byte_count - 1u - index] = (uint8_t)((value >> (BITS_PER_BYTE * index)) & BYTE_MASK);
    }
}

uint16_t le_read_u16(const uint8_t * p_data)
{
    return (uint16_t)read_little_endian(p_data, U16_SIZE);
}

uint32_t le_read_u32(const uint8_t * p_data)
{
    return (uint32_t)read_little_endian(p_data, U32_SIZE);
}

void le_write_u16(uint8_t * p_data, uint16_t value)
{
    write_little_endian(p_data, value, U16_SIZE);
}

void le_write_u32(uint8_t * p_data, uint32_t value)
{
    write_little_endian(p_data, value, U32_SIZE);
}

uint16_t be_read_u16(const uint8_t * p_data)
{
    return (uint16_t)read_big_endian(p_data, U16_SIZE);
}

uint32_t be_read_u24(const uint8_t * p_data)
{
    return (uint32_t)read_big_endian(p_data, U24_SIZE);
}

uint32_t be_read_u32(const uint8_t * p_data)
{
    return (uint32_t)read_big_endian(p_data, U32_SIZE);
}

uint64_t be_read_u64(const uint8_t * p_data)
{
    return read_big_endian(p_data, U64_SIZE);
}

void be_write_u16(uint8_t * p_data, uint16_t value)
{
    write_big_endian(p_data, value, U16_SIZE);
}

void be_write_u24(uint8_t * p_data, uint32_t value)
{
    write_big_endian(p_data, value, U24_SIZE);
}

void be_write_u32(uint8_t * p_data, uint32_t value)
{
    write_big_endian(p_data, value, U32_SIZE);
}

void be_write_u64(uint8_t * p_data, uint64_t value)
{
    write_big_endian(p_data, value, U64_SIZE);
}

double f32_from_bits(uint32_t bits)
{
    union
    {
        uint32_t raw;
        float value;
    } convert;

    convert.raw = bits;

    return (double)convert.value;
}

double f64_from_bits(uint64_t bits)
{
    union
    {
        uint64_t raw;
        double value;
    } convert;

    convert.raw = bits;

    return convert.value;
}

bool file_open(const wchar_t * p_path, bool writable, file_t * p_file)
{
    bool ok = false;
    DWORD access = 0u;
    LARGE_INTEGER size = { 0 };

    if ((NULL == p_path) || (NULL == p_file))
    {
        goto cleanup;
    }
    p_file->h_file = INVALID_HANDLE_VALUE;
    p_file->size = 0u;
    access = GENERIC_READ;
    if (true == writable)
    {
        access |= GENERIC_WRITE;
    }
    p_file->h_file = CreateFileW(p_path, access, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (INVALID_HANDLE_VALUE == p_file->h_file)
    {
        goto cleanup;
    }
    if (0 == GetFileSizeEx(p_file->h_file, &size))
    {
        file_close(p_file);
        goto cleanup;
    }
    p_file->size = (uint64_t)size.QuadPart;
    ok = true;

cleanup:

    return ok;
}

bool file_create(const wchar_t * p_path, file_t * p_file)
{
    bool ok = false;

    if ((NULL == p_path) || (NULL == p_file))
    {
        goto cleanup;
    }
    p_file->size = 0u;
    p_file->h_file = CreateFileW(p_path, GENERIC_READ | GENERIC_WRITE, 0u, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (INVALID_HANDLE_VALUE == p_file->h_file)
    {
        goto cleanup;
    }
    ok = true;

cleanup:

    return ok;
}

void file_close(file_t * p_file)
{
    if (NULL == p_file)
    {
        return;
    }
    if ((INVALID_HANDLE_VALUE != p_file->h_file) && (NULL != p_file->h_file))
    {
        CloseHandle(p_file->h_file);
    }
    p_file->h_file = INVALID_HANDLE_VALUE;
    p_file->size = 0u;
}

static bool file_seek(file_t * p_file, uint64_t offset)
{
    bool ok = false;
    LARGE_INTEGER position = { 0 };

    position.QuadPart = (LONGLONG)offset;
    ok = (0 != SetFilePointerEx(p_file->h_file, position, NULL, FILE_BEGIN));

    return ok;
}

bool file_read_at(file_t * p_file, uint64_t offset, byte_span_t * p_span)
{
    bool ok = false;
    uint64_t remaining = 0u;
    uint64_t done = 0u;
    DWORD chunk = 0u;
    DWORD bytes_read = 0u;

    if ((NULL == p_file) || (NULL == p_span) || (NULL == p_span->p_data))
    {
        goto cleanup;
    }
    if (false == file_seek(p_file, offset))
    {
        goto cleanup;
    }
    remaining = p_span->size;
    while (0u != remaining)
    {
        chunk = (PLATFORM_READ_LIMIT_PER_CALL < remaining) ? PLATFORM_READ_LIMIT_PER_CALL : (DWORD)remaining;
        if (0 == ReadFile(p_file->h_file, &p_span->p_data[done], chunk, &bytes_read, NULL))
        {
            goto cleanup;
        }
        if (0u == bytes_read)
        {
            goto cleanup;
        }
        done += bytes_read;
        remaining -= bytes_read;
    }
    ok = true;

cleanup:

    return ok;
}

bool file_write_at(file_t * p_file, uint64_t offset, const byte_span_t * p_span)
{
    bool ok = false;
    uint64_t remaining = 0u;
    uint64_t done = 0u;
    DWORD chunk = 0u;
    DWORD bytes_written = 0u;

    if ((NULL == p_file) || (NULL == p_span) || (NULL == p_span->p_data))
    {
        goto cleanup;
    }
    if (false == file_seek(p_file, offset))
    {
        goto cleanup;
    }
    remaining = p_span->size;
    while (0u != remaining)
    {
        chunk = (PLATFORM_READ_LIMIT_PER_CALL < remaining) ? PLATFORM_READ_LIMIT_PER_CALL : (DWORD)remaining;
        if (0 == WriteFile(p_file->h_file, &p_span->p_data[done], chunk, &bytes_written, NULL))
        {
            goto cleanup;
        }
        if (chunk != bytes_written)
        {
            goto cleanup;
        }
        done += bytes_written;
        remaining -= bytes_written;
    }
    if ((offset + p_span->size) > p_file->size)
    {
        p_file->size = offset + p_span->size;
    }
    ok = true;

cleanup:

    return ok;
}

bool file_append(file_t * p_file, const byte_span_t * p_span)
{
    bool ok = false;

    if (NULL == p_file)
    {
        goto cleanup;
    }
    ok = file_write_at(p_file, p_file->size, p_span);

cleanup:

    return ok;
}

bool file_copy_range(file_copy_t * p_copy, uint64_t offset, uint64_t length)
{
    bool ok = false;
    byte_span_t chunk = { 0 };
    byte_span_t window = { 0 };
    uint64_t remaining = 0u;
    uint64_t position = 0u;

    if ((NULL == p_copy) || (NULL == p_copy->p_source) || (NULL == p_copy->p_target))
    {
        goto cleanup;
    }
    if (0u == length)
    {
        ok = true;
        goto cleanup;
    }
    if (false == span_alloc(&chunk, (PLATFORM_IO_CHUNK_SIZE > length) ? length : PLATFORM_IO_CHUNK_SIZE))
    {
        goto cleanup;
    }
    remaining = length;
    position = offset;
    while (0u != remaining)
    {
        window.p_data = chunk.p_data;
        window.size = (remaining < chunk.size) ? remaining : chunk.size;
        if (false == file_read_at(p_copy->p_source, position, &window))
        {
            goto cleanup;
        }
        if (false == file_append(p_copy->p_target, &window))
        {
            goto cleanup;
        }
        position += window.size;
        remaining -= window.size;
    }
    ok = true;

cleanup:
    span_free(&chunk);

    return ok;
}

bool file_truncate(file_t * p_file, uint64_t new_size)
{
    bool ok = false;

    if ((NULL == p_file) || (INVALID_HANDLE_VALUE == p_file->h_file))
    {
        goto cleanup;
    }
    if (false == file_seek(p_file, new_size))
    {
        goto cleanup;
    }
    if (0 == SetEndOfFile(p_file->h_file))
    {
        goto cleanup;
    }
    p_file->size = new_size;
    ok = true;

cleanup:

    return ok;
}

bool file_read_whole(const wchar_t * p_path, uint64_t max_size, byte_span_t * p_out)
{
    bool ok = false;
    file_t file = { 0 };
    bool opened = false;

    file.h_file = INVALID_HANDLE_VALUE;
    if ((NULL == p_path) || (NULL == p_out))
    {
        goto cleanup;
    }
    p_out->p_data = NULL;
    p_out->size = 0u;
    if (false == file_open(p_path, false, &file))
    {
        goto cleanup;
    }
    opened = true;
    if ((0u == file.size) || (max_size < file.size))
    {
        goto cleanup;
    }
    if (false == span_alloc(p_out, file.size))
    {
        goto cleanup;
    }
    if (false == file_read_at(&file, 0u, p_out))
    {
        span_free(p_out);
        goto cleanup;
    }
    ok = true;

cleanup:
    if (true == opened)
    {
        file_close(&file);
    }

    return ok;
}

bool file_replace(const wchar_t * p_temp_path, const wchar_t * p_final_path, bool keep_backup)
{
    bool ok = false;
    wchar_t * p_backup_path = NULL;
    DWORD attributes = 0u;

    if ((NULL == p_temp_path) || (NULL == p_final_path))
    {
        goto cleanup;
    }
    attributes = GetFileAttributesW(p_final_path);
    if (INVALID_FILE_ATTRIBUTES == attributes)
    {
        ok = (0 != MoveFileExW(p_temp_path, p_final_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED));
        goto cleanup;
    }
    if (true == keep_backup)
    {
        p_backup_path = str_concat(p_final_path, L".bak");
        if (NULL == p_backup_path)
        {
            goto cleanup;
        }
        DeleteFileW(p_backup_path);
    }
    ok = (0 != ReplaceFileW(p_final_path, p_temp_path, p_backup_path, REPLACEFILE_IGNORE_MERGE_ERRORS | REPLACEFILE_IGNORE_ACL_ERRORS, NULL, NULL));
    if (false == ok)
    {
        if (true == keep_backup)
        {
            if (0 == CopyFileW(p_final_path, p_backup_path, FALSE))
            {
                goto cleanup;
            }
        }
        ok = (0 != MoveFileExW(p_temp_path, p_final_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED));
    }

cleanup:
    mem_free(p_backup_path);

    return ok;
}

bool file_make_backup(const wchar_t * p_path)
{
    bool ok = false;
    wchar_t * p_backup_path = NULL;

    if (NULL == p_path)
    {
        goto cleanup;
    }
    p_backup_path = str_concat(p_path, L".bak");
    if (NULL == p_backup_path)
    {
        goto cleanup;
    }
    ok = (0 != CopyFileW(p_path, p_backup_path, FALSE));

cleanup:
    mem_free(p_backup_path);

    return ok;
}

static bool path_list_add(path_list_t * p_list, wchar_t * p_path)
{
    bool ok = false;
    wchar_t ** pp_grown = NULL;
    uint32_t new_capacity = 0u;

    if ((NULL == p_list) || (NULL == p_path))
    {
        mem_free(p_path);
        goto cleanup;
    }
    if (p_list->count == p_list->capacity)
    {
        new_capacity = (0u == p_list->capacity) ? PLATFORM_LIST_INITIAL_CAPACITY : (p_list->capacity * PLATFORM_GROWTH_FACTOR);
        pp_grown = (wchar_t **)mem_realloc(p_list->pp_paths, (uint64_t)new_capacity * sizeof(wchar_t *));
        if (NULL == pp_grown)
        {
            mem_free(p_path);
            goto cleanup;
        }
        p_list->pp_paths = pp_grown;
        p_list->capacity = new_capacity;
    }
    p_list->pp_paths[p_list->count] = p_path;
    p_list->count++;
    ok = true;

cleanup:

    return ok;
}

static uint64_t path_directory_length(const wchar_t * p_pattern)
{
    uint64_t length = 0u;
    uint64_t index = 0u;

    length = str_length(p_pattern);
    index = length;
    while (0u != index)
    {
        index--;
        if ((L'\\' == p_pattern[index]) || (L'/' == p_pattern[index]) || (L':' == p_pattern[index]))
        {
            length = index + 1u;
            goto cleanup;
        }
    }
    length = 0u;

cleanup:

    return length;
}

bool path_list_expand(const wchar_t * p_pattern, path_list_t * p_list)
{
    bool ok = false;
    HANDLE h_find = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATAW * p_found = NULL;
    wchar_t * p_directory = NULL;
    wchar_t * p_full = NULL;
    uint64_t directory_length = 0u;

    if ((NULL == p_pattern) || (NULL == p_list))
    {
        goto cleanup;
    }
    if ((NULL == str_find_char(p_pattern, L'*')) && (NULL == str_find_char(p_pattern, L'?')))
    {
        ok = path_list_add(p_list, str_duplicate(p_pattern));
        goto cleanup;
    }
    p_found = (WIN32_FIND_DATAW *)mem_alloc(sizeof(WIN32_FIND_DATAW));
    if (NULL == p_found)
    {
        goto cleanup;
    }
    directory_length = path_directory_length(p_pattern);
    p_directory = str_duplicate_range(p_pattern, directory_length);
    if (NULL == p_directory)
    {
        goto cleanup;
    }
    h_find = FindFirstFileW(p_pattern, p_found);
    if (INVALID_HANDLE_VALUE == h_find)
    {
        goto cleanup;
    }
    do
    {
        if (0u != (p_found->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            continue;
        }
        p_full = str_concat(p_directory, p_found->cFileName);
        if (true == path_list_add(p_list, p_full))
        {
            ok = true;
        }
    } while (0 != FindNextFileW(h_find, p_found));

cleanup:
    if (INVALID_HANDLE_VALUE != h_find)
    {
        FindClose(h_find);
    }
    mem_free(p_directory);
    mem_free(p_found);

    return ok;
}

void path_list_free(path_list_t * p_list)
{
    uint32_t index = 0u;

    if (NULL == p_list)
    {
        return;
    }
    for (index = 0u; index < p_list->count; index++)
    {
        mem_free(p_list->pp_paths[index]);
    }
    mem_free(p_list->pp_paths);
    p_list->pp_paths = NULL;
    p_list->count = 0u;
    p_list->capacity = 0u;
}

void con_init(void)
{
    DWORD mode = 0u;

    g_h_output = GetStdHandle(STD_OUTPUT_HANDLE);
    g_output_is_console = (0 != GetConsoleMode(g_h_output, &mode));
}

void con_write(const wchar_t * p_text)
{
    uint64_t length = 0u;
    DWORD written = 0u;
    int needed = 0;
    char * p_utf8 = NULL;

    if (NULL != g_p_capture)
    {
        sb_text(g_p_capture, p_text);

        return;
    }
    length = str_length(p_text);
    if (0u == length)
    {
        goto cleanup;
    }
    if (true == g_output_is_console)
    {
        WriteConsoleW(g_h_output, p_text, (DWORD)length, &written, NULL);
        goto cleanup;
    }
    needed = WideCharToMultiByte(CP_UTF8, 0u, p_text, (int)length, NULL, 0, NULL, NULL);
    if (0 >= needed)
    {
        goto cleanup;
    }
    p_utf8 = (char *)mem_alloc((uint64_t)needed);
    if (NULL == p_utf8)
    {
        goto cleanup;
    }
    WideCharToMultiByte(CP_UTF8, 0u, p_text, (int)length, p_utf8, needed, NULL, NULL);
    WriteFile(g_h_output, p_utf8, (DWORD)needed, &written, NULL);

cleanup:
    mem_free(p_utf8);
}

void con_write_line(const wchar_t * p_text)
{
    con_write(p_text);
    con_write(L"\r\n");
}

bool sb_init(str_builder_t * p_builder)
{
    bool ok = false;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    p_builder->p_data = NULL;
    p_builder->length = 0u;
    p_builder->capacity = 0u;
    ok = true;

cleanup:

    return ok;
}

void sb_free(str_builder_t * p_builder)
{
    if (NULL != p_builder)
    {
        mem_free(p_builder->p_data);
        p_builder->p_data = NULL;
        p_builder->length = 0u;
        p_builder->capacity = 0u;
    }
}

void sb_reset(str_builder_t * p_builder)
{
    if (NULL == p_builder)
    {
        return;
    }
    p_builder->length = 0u;
    if (NULL != p_builder->p_data)
    {
        p_builder->p_data[0] = L'\0';
    }
}

static bool sb_reserve(str_builder_t * p_builder, uint64_t needed_chars)
{
    bool ok = false;
    uint64_t new_capacity = 0u;
    wchar_t * p_new_data = NULL;

    if (needed_chars <= p_builder->capacity)
    {
        ok = true;
        goto cleanup;
    }
    if (PLATFORM_ALLOC_LIMIT < needed_chars)
    {
        goto cleanup;
    }
    new_capacity = (0u == p_builder->capacity) ? PLATFORM_BUILDER_INITIAL_CAPACITY : p_builder->capacity;
    while (new_capacity < needed_chars)
    {
        new_capacity *= PLATFORM_GROWTH_FACTOR;
    }
    p_new_data = (wchar_t *)mem_realloc(p_builder->p_data, new_capacity * sizeof(wchar_t));
    if (NULL == p_new_data)
    {
        goto cleanup;
    }
    p_builder->p_data = p_new_data;
    p_builder->capacity = new_capacity;
    ok = true;

cleanup:

    return ok;
}

static bool sb_chars(str_builder_t * p_builder, const wchar_t * p_text, uint64_t count)
{
    bool ok = false;

    if (0u == count)
    {
        ok = true;
        goto cleanup;
    }
    if (false == sb_reserve(p_builder, p_builder->length + count + 1u))
    {
        goto cleanup;
    }
    mem_copy(&p_builder->p_data[p_builder->length], p_text, count * sizeof(wchar_t));
    p_builder->length += count;
    p_builder->p_data[p_builder->length] = L'\0';
    ok = true;

cleanup:

    return ok;
}

bool sb_text(str_builder_t * p_builder, const wchar_t * p_text)
{
    bool ok = false;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    ok = sb_chars(p_builder, p_text, str_length(p_text));

cleanup:

    return ok;
}

bool sb_u64_pad(str_builder_t * p_builder, uint64_t value, uint32_t min_digits)
{
    bool ok = false;
    wchar_t * p_digits = NULL;
    uint32_t index = 0u;
    uint32_t digit_count = 0u;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    p_digits = (wchar_t *)mem_alloc((PLATFORM_DECIMAL_DIGITS_MAX + 1u) * sizeof(wchar_t));
    if (NULL == p_digits)
    {
        goto cleanup;
    }
    index = PLATFORM_DECIMAL_DIGITS_MAX;
    p_digits[index] = L'\0';
    do
    {
        index--;
        digit_count++;
        p_digits[index] = (wchar_t)(L'0' + (value % PLATFORM_DECIMAL_BASE));
        value /= PLATFORM_DECIMAL_BASE;
    } while ((0u != value) && (0u != index));
    while ((digit_count < min_digits) && (0u != index))
    {
        index--;
        digit_count++;
        p_digits[index] = L'0';
    }
    ok = sb_text(p_builder, &p_digits[index]);

cleanup:
    mem_free(p_digits);

    return ok;
}

bool sb_u64(str_builder_t * p_builder, uint64_t value)
{
    bool ok = false;

    ok = sb_u64_pad(p_builder, value, 1u);

    return ok;
}

bool sb_hex(str_builder_t * p_builder, uint64_t value, uint32_t digits)
{
    bool ok = false;
    wchar_t * p_text = NULL;
    uint32_t index = 0u;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    if ((0u == digits) || (PLATFORM_HEX_DIGITS_MAX < digits))
    {
        digits = PLATFORM_HEX_DIGITS_MAX;
    }
    p_text = (wchar_t *)mem_alloc((PLATFORM_HEX_DIGITS_MAX + 1u) * sizeof(wchar_t));
    if (NULL == p_text)
    {
        goto cleanup;
    }
    index = digits;
    p_text[index] = L'\0';
    while (0u != index)
    {
        index--;
        p_text[index] = g_hex_digits[value & NIBBLE_MASK];
        value >>= NIBBLE_BITS;
    }
    if (false == sb_text(p_builder, L"0x"))
    {
        goto cleanup;
    }
    ok = sb_text(p_builder, p_text);

cleanup:
    mem_free(p_text);

    return ok;
}

bool sb_hex_bytes(str_builder_t * p_builder, const byte_span_t * p_span, wchar_t separator)
{
    bool ok = false;
    uint64_t index = 0u;

    if ((NULL == p_builder) || (NULL == p_span))
    {
        goto cleanup;
    }
    ok = true;
    for (index = 0u; (true == ok) && (index < p_span->size); index++)
    {
        if ((0u != index) && (L'\0' != separator))
        {
            ok = sb_char(p_builder, separator);
        }
        ok = ok && sb_char(p_builder, g_hex_digits[(p_span->p_data[index] >> NIBBLE_BITS) & NIBBLE_MASK]);
        ok = ok && sb_char(p_builder, g_hex_digits[p_span->p_data[index] & NIBBLE_MASK]);
    }

cleanup:

    return ok;
}

bool sb_fourcc(str_builder_t * p_builder, uint32_t fourcc)
{
    bool ok = false;
    wchar_t * p_text = NULL;
    uint32_t index = 0u;
    uint8_t byte_value = 0u;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    p_text = (wchar_t *)mem_alloc((PLATFORM_FOURCC_CHAR_COUNT + 1u) * sizeof(wchar_t));
    if (NULL == p_text)
    {
        goto cleanup;
    }
    for (index = 0u; index < PLATFORM_FOURCC_CHAR_COUNT; index++)
    {
        byte_value = (uint8_t)((fourcc >> (BITS_PER_BYTE * index)) & BYTE_MASK);
        p_text[index] = (wchar_t)byte_value;
        if ((PLATFORM_MIN_PRINTABLE_CHAR > byte_value) || (PLATFORM_DELETE_CHAR == byte_value))
        {
            p_text[index] = L'?';
        }
    }
    p_text[PLATFORM_FOURCC_CHAR_COUNT] = L'\0';
    ok = sb_text(p_builder, p_text);

cleanup:
    mem_free(p_text);

    return ok;
}

static bool sb_codepage_span(str_builder_t * p_builder, UINT code_page, const byte_span_t * p_span)
{
    bool ok = false;
    int needed = 0;
    wchar_t * p_wide = NULL;
    uint64_t text_size = 0u;

    if ((NULL == p_builder) || (NULL == p_span))
    {
        goto cleanup;
    }
    text_size = p_span->size;
    if (CP_ACP == code_page)
    {
        text_size = 0u;
        while ((text_size < p_span->size) && (0u != p_span->p_data[text_size]))
        {
            text_size++;
        }
    }
    if ((NULL == p_span->p_data) || (0u == text_size))
    {
        ok = true;
        goto cleanup;
    }
    needed = MultiByteToWideChar(code_page, 0u, (const char *)p_span->p_data, (int)text_size, NULL, 0);
    if (0 >= needed)
    {
        goto cleanup;
    }
    p_wide = (wchar_t *)mem_alloc(((uint64_t)needed + 1u) * sizeof(wchar_t));
    if (NULL == p_wide)
    {
        goto cleanup;
    }
    MultiByteToWideChar(code_page, 0u, (const char *)p_span->p_data, (int)text_size, p_wide, needed);
    p_wide[needed] = L'\0';
    ok = sb_text(p_builder, p_wide);

cleanup:
    mem_free(p_wide);

    return ok;
}

bool sb_utf8_span(str_builder_t * p_builder, const byte_span_t * p_span)
{
    bool ok = false;

    ok = sb_codepage_span(p_builder, CP_UTF8, p_span);

    return ok;
}

bool sb_ansi_span(str_builder_t * p_builder, const byte_span_t * p_span)
{
    bool ok = false;

    ok = sb_codepage_span(p_builder, CP_ACP, p_span);

    return ok;
}

bool sb_text_span_auto(str_builder_t * p_builder, const byte_span_t * p_span)
{
    bool ok = false;
    byte_span_t trimmed = { 0 };

    if ((NULL == p_builder) || (NULL == p_span))
    {
        goto cleanup;
    }
    trimmed.p_data = p_span->p_data;
    trimmed.size = 0u;
    while ((trimmed.size < p_span->size) && (0u != p_span->p_data[trimmed.size]))
    {
        trimmed.size++;
    }
    if (true == utf8_is_valid(&trimmed))
    {
        ok = sb_codepage_span(p_builder, CP_UTF8, &trimmed);
    }
    else
    {
        ok = sb_codepage_span(p_builder, CP_ACP, &trimmed);
    }

cleanup:

    return ok;
}

bool sb_char(str_builder_t * p_builder, wchar_t character)
{
    bool ok = false;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    ok = sb_chars(p_builder, &character, 1u);

cleanup:

    return ok;
}

bool sb_json_string(str_builder_t * p_builder, const wchar_t * p_text)
{
    bool ok = false;
    uint64_t index = 0u;
    wchar_t character = L'\0';

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    if (NULL == p_text)
    {
        ok = sb_text(p_builder, L"null");
        goto cleanup;
    }
    ok = sb_char(p_builder, L'"');
    while ((true == ok) && (L'\0' != p_text[index]))
    {
        character = p_text[index];
        if ((L'"' == character) || (L'\\' == character))
        {
            ok = sb_char(p_builder, L'\\');
            ok = ok && sb_char(p_builder, character);
        }
        else if (L'\n' == character)
        {
            ok = sb_text(p_builder, L"\\n");
        }
        else if (L'\r' == character)
        {
            ok = sb_text(p_builder, L"\\r");
        }
        else if (L'\t' == character)
        {
            ok = sb_text(p_builder, L"\\t");
        }
        else if (PLATFORM_MIN_PRINTABLE_CHAR > character)
        {
            ok = sb_text(p_builder, JSON_CONTROL_ESCAPE_PREFIX);
            ok = ok && sb_char(p_builder, g_hex_digits[(character >> NIBBLE_BITS) & NIBBLE_MASK]);
            ok = ok && sb_char(p_builder, g_hex_digits[character & NIBBLE_MASK]);
        }
        else
        {
            ok = sb_char(p_builder, character);
        }
        index++;
    }
    ok = ok && sb_char(p_builder, L'"');

cleanup:

    return ok;
}

bool sb_duration(str_builder_t * p_builder, uint64_t milliseconds)
{
    bool ok = false;
    uint64_t total_seconds = 0u;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    total_seconds = milliseconds / MILLISECONDS_PER_SECOND;
    ok = sb_u64(p_builder, total_seconds / (SECONDS_PER_MINUTE * MINUTES_PER_HOUR));
    ok = ok && sb_text(p_builder, L":");
    ok = ok && sb_u64_pad(p_builder, (total_seconds / SECONDS_PER_MINUTE) % MINUTES_PER_HOUR, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L":");
    ok = ok && sb_u64_pad(p_builder, total_seconds % SECONDS_PER_MINUTE, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L".");
    ok = ok && sb_u64_pad(p_builder, milliseconds % MILLISECONDS_PER_SECOND, PLATFORM_THREE_DIGITS);

cleanup:

    return ok;
}

bool sb_filetime(str_builder_t * p_builder, uint64_t filetime_ticks)
{
    bool ok = false;
    FILETIME file_time = { 0 };
    SYSTEMTIME system_time = { 0 };

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    if (0u == filetime_ticks)
    {
        ok = sb_text(p_builder, L"(not set)");
        goto cleanup;
    }
    file_time.dwLowDateTime = (DWORD)(filetime_ticks & U32_MASK);
    file_time.dwHighDateTime = (DWORD)(filetime_ticks >> BITS_PER_U32);
    if (0 == FileTimeToSystemTime(&file_time, &system_time))
    {
        ok = sb_text(p_builder, L"(invalid time)");
        goto cleanup;
    }
    ok = sb_u64_pad(p_builder, system_time.wYear, PLATFORM_YEAR_DIGITS);
    ok = ok && sb_text(p_builder, L"-");
    ok = ok && sb_u64_pad(p_builder, system_time.wMonth, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L"-");
    ok = ok && sb_u64_pad(p_builder, system_time.wDay, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L" ");
    ok = ok && sb_u64_pad(p_builder, system_time.wHour, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L":");
    ok = ok && sb_u64_pad(p_builder, system_time.wMinute, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L":");
    ok = ok && sb_u64_pad(p_builder, system_time.wSecond, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, L" UTC");

cleanup:

    return ok;
}

bool sb_bytes_paren(str_builder_t * p_builder, uint64_t byte_count, uint64_t min_bytes)
{
    bool ok = false;
    uint64_t divisor = 0u;
    uint64_t hundredths = 0u;
    const wchar_t * p_unit = NULL;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    if (byte_count < min_bytes)
    {
        ok = true;
        goto cleanup;
    }
    if (PLATFORM_BYTES_PER_GIB <= byte_count)
    {
        divisor = PLATFORM_BYTES_PER_GIB;
        p_unit = L" GB)";
    }
    else if (PLATFORM_BYTES_PER_MIB <= byte_count)
    {
        divisor = PLATFORM_BYTES_PER_MIB;
        p_unit = L" MB)";
    }
    else if (PLATFORM_BYTES_PER_KIB <= byte_count)
    {
        divisor = PLATFORM_BYTES_PER_KIB;
        p_unit = L" KB)";
    }
    else
    {
        ok = true;
        goto cleanup;
    }
    hundredths = (byte_count * PLATFORM_PERCENT_SCALE) / divisor;
    ok = sb_text(p_builder, L" (");
    ok = ok && sb_u64(p_builder, hundredths / PLATFORM_PERCENT_SCALE);
    ok = ok && sb_text(p_builder, L".");
    ok = ok && sb_u64_pad(p_builder, hundredths % PLATFORM_PERCENT_SCALE, PLATFORM_TWO_DIGITS);
    ok = ok && sb_text(p_builder, p_unit);

cleanup:

    return ok;
}

wchar_t * sb_take(str_builder_t * p_builder)
{
    wchar_t * p_result = NULL;

    if (NULL == p_builder)
    {
        goto cleanup;
    }
    if (NULL == p_builder->p_data)
    {
        p_result = str_duplicate(L"");
        goto cleanup;
    }
    p_result = p_builder->p_data;
    p_builder->p_data = NULL;
    p_builder->length = 0u;
    p_builder->capacity = 0u;

cleanup:

    return p_result;
}

void con_capture_begin(str_builder_t * p_builder)
{
    g_p_capture = p_builder;
}

void con_capture_end(void)
{
    g_p_capture = NULL;
}

static void con_write_built(str_builder_t * p_builder)
{
    if (NULL != p_builder->p_data)
    {
        con_write(p_builder->p_data);
    }
    sb_free(p_builder);
}

void con_write_u64(uint64_t value)
{
    str_builder_t builder = { 0 };

    sb_u64(&builder, value);
    con_write_built(&builder);
}

void con_write_u64_pad(uint64_t value, uint32_t min_digits)
{
    str_builder_t builder = { 0 };

    sb_u64_pad(&builder, value, min_digits);
    con_write_built(&builder);
}

void con_write_hex(uint64_t value, uint32_t digits)
{
    str_builder_t builder = { 0 };

    sb_hex(&builder, value, digits);
    con_write_built(&builder);
}

void con_write_fourcc(uint32_t fourcc)
{
    str_builder_t builder = { 0 };

    sb_fourcc(&builder, fourcc);
    con_write_built(&builder);
}

void con_write_indent(uint32_t depth)
{
    uint32_t index = 0u;

    for (index = 0u; index < depth; index++)
    {
        con_write(L"  ");
    }
}

void con_write_utf8_span(const byte_span_t * p_span)
{
    str_builder_t builder = { 0 };

    sb_utf8_span(&builder, p_span);
    con_write_built(&builder);
}

void con_write_ansi_span(const byte_span_t * p_span)
{
    str_builder_t builder = { 0 };

    sb_ansi_span(&builder, p_span);
    con_write_built(&builder);
}

void con_write_duration(uint64_t milliseconds)
{
    str_builder_t builder = { 0 };

    sb_duration(&builder, milliseconds);
    con_write_built(&builder);
}

void con_write_filetime(uint64_t filetime_ticks)
{
    str_builder_t builder = { 0 };

    sb_filetime(&builder, filetime_ticks);
    con_write_built(&builder);
}

uint64_t time_1904_to_filetime(uint64_t seconds)
{
    uint64_t ticks = 0u;

    ticks = (seconds + SECONDS_1601_TO_1904) * FILETIME_TICKS_PER_SECOND;

    return ticks;
}

uint64_t time_2001_ns_to_filetime(int64_t nanoseconds)
{
    int64_t ticks = 0;
    uint64_t result = 0u;

    ticks = (nanoseconds / NANOSECONDS_PER_FILETIME_TICK) + (int64_t)(SECONDS_1601_TO_2001 * FILETIME_TICKS_PER_SECOND);
    if (0 < ticks)
    {
        result = (uint64_t)ticks;
    }

    return result;
}
