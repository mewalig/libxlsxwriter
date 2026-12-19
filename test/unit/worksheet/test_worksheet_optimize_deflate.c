/*
 * Tests for the lib_xlsx_writer library.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include <string.h>

#include "../ctest.h"
#include "../helper.h"

#include "xlsxwriter/worksheet.h"
#include "xlsxwriter/deflate_stream.h"

#ifdef LXW_HAS_DEFLATE_STREAM

#define ROWS 2000
#define ROWS_STRINGS 20000

static size_t
count(const char *s, const char *what)
{
    size_t n = 0;
    for (s = strstr(s, what); s; s = strstr(s + 1, what))
        n++;
    return n;
}

static char *
read_all(FILE *file)
{
    long size;
    char *text;

    fflush(file);
    size = ftell(file);
    text = calloc((size_t) size + 1, 1);
    rewind(file);
    if (text && fread(text, 1, (size_t) size, file) != (size_t) size)
        text[0] = '\0';
    return text;
}

/* constant_memory: the rows are deflated as they are written, so the
 * temporary file holds a fraction of their XML. */
CTEST(worksheet, optimize_deflate_tmpfile) {

    lxw_worksheet_init_data init_data = { 0 };
    lxw_worksheet *worksheet;
    lxw_row_t row;
    long compressed;

    init_data.optimize = LXW_TRUE;
    worksheet = lxw_worksheet_new(&init_data);
    ASSERT_TRUE(worksheet->optimize_stream != NULL);
    ASSERT_TRUE(worksheet->file == worksheet->optimize_stream->file);

    for (row = 0; row < ROWS; row++)
        worksheet_write_number(worksheet, row, 0, 1234.5, NULL);
    lxw_worksheet_write_single_row(worksheet);

    ASSERT_EQUAL(0, lxw_deflate_stream_end_segment(worksheet->optimize_stream));
    fflush(worksheet->optimize_tmpfile);
    compressed = ftell(worksheet->optimize_tmpfile);
    ASSERT_TRUE(compressed > 0);
    ASSERT_TRUE((uint64_t) compressed * 4 < worksheet->optimize_stream->size);

    lxw_worksheet_free(worksheet);
}

/* Assembled into a plain FILE, the deflated rows are inflated in place. */
CTEST(worksheet, optimize_deflate_assemble_plain_file) {

    lxw_worksheet_init_data init_data = { 0 };
    lxw_worksheet *worksheet;
    FILE *testfile = lxw_tmpfile(NULL);
    lxw_row_t row;
    char *got;

    init_data.optimize = LXW_TRUE;
    worksheet = lxw_worksheet_new(&init_data);
    /* At this size the flush that ends the rows' segment fills the deflate
     * buffer: the rest of the flush takes another call. */
    for (row = 0; row < ROWS_STRINGS; row++) {
        char string[32];
        lxw_snprintf(string, sizeof(string), "row %d", (int) row);
        worksheet_write_number(worksheet, row, 0, row * 1.5, NULL);
        worksheet_write_string(worksheet, row, 1, string, NULL);
    }
    lxw_worksheet_write_single_row(worksheet);

    worksheet->file = testfile;
    lxw_worksheet_assemble_xml_file(worksheet);
    ASSERT_TRUE(worksheet->optimize_stream == NULL);

    got = read_all(testfile);
    ASSERT_TRUE(got != NULL);
    ASSERT_EQUAL(ROWS_STRINGS, (int) count(got, "<row "));
    ASSERT_TRUE(strstr(got, "<t>row 19999</t></is></c></row></sheetData>")
                != NULL);

    free(got);
    fclose(testfile);
    lxw_worksheet_free(worksheet);
}

/* A segment of one stream spliced into another: the joined output inflates
 * to the text in order, and the CRC and size cover all of it. */
CTEST(worksheet, optimize_deflate_splice) {

    const char *exp = "<a>goodbye, goodbye|hello, hello, hello|goodbye, goodbye</a>";
    FILE *seg = lxw_tmpfile(NULL);
    FILE *out = lxw_tmpfile(NULL);
    FILE *text = lxw_tmpfile(NULL);
    lxw_deflate_stream *inner = lxw_deflate_stream_new(lxw_deflate_sink_file,
                                                       seg);
    lxw_deflate_stream *outer = lxw_deflate_stream_new(lxw_deflate_sink_file,
                                                       out);
    char *got;

    fputs("|hello, hello, hello|", inner->file);
    ASSERT_EQUAL(0, lxw_deflate_stream_end_segment(inner));

    /* The text after the splice repeats the text before it: a segment
     * that referred back across the splice would inflate wrongly. */
    fputs("<a>goodbye, goodbye", outer->file);
    ASSERT_EQUAL(0, lxw_deflate_stream_splice(outer, seg, inner->crc,
                                              inner->size));
    fputs("goodbye, goodbye</a>", outer->file);
    ASSERT_EQUAL(0, lxw_deflate_stream_finish(outer));

    ASSERT_EQUAL((int) strlen(exp), (int) outer->size);
    ASSERT_TRUE(outer->crc == crc32(crc32(0L, Z_NULL, 0),
                                    (const Bytef *) exp,
                                    (uInt) strlen(exp)));

    ASSERT_EQUAL(0, lxw_deflate_inflate_file(out, text));
    got = read_all(text);
    ASSERT_STR(exp, got);

    free(got);
    lxw_deflate_stream_free(inner);
    lxw_deflate_stream_free(outer);
    fclose(seg);
    fclose(out);
    fclose(text);
}

/* The write function as stdio calls it: musl's fflush() passes (NULL, 0),
 * which must leave the CRC alone. */
int _write(lxw_deflate_stream *self, const char *buf, size_t len);

CTEST(worksheet, optimize_deflate_empty_write) {

    const char *exp = "hello, world";
    FILE *out = tmpfile();
    lxw_deflate_stream *s = lxw_deflate_stream_new(lxw_deflate_sink_file,
                                                   out);

    ASSERT_TRUE(s != NULL);
    fputs("hello, ", s->file);
    fflush(s->file);
    ASSERT_EQUAL(0, _write(s, NULL, 0));
    fputs("world", s->file);
    fflush(s->file);
    ASSERT_EQUAL(0, _write(s, NULL, 0));
    ASSERT_EQUAL(0, lxw_deflate_stream_finish(s));

    ASSERT_EQUAL((int) strlen(exp), (int) s->size);
    ASSERT_TRUE(s->crc == crc32(crc32(0L, Z_NULL, 0), (const Bytef *) exp,
                                (uInt) strlen(exp)));

    lxw_deflate_stream_free(s);
    fclose(out);
}

/* A caller that closes the rows' temporary file and sets it to NULL before
 * freeing the workbook, as one does when adding a VBA project fails. */
CTEST(worksheet, optimize_deflate_free_closed_tmpfile) {

    lxw_worksheet_init_data init_data = { 0 };
    lxw_worksheet *worksheet;

    init_data.optimize = LXW_TRUE;
    worksheet = lxw_worksheet_new(&init_data);
    ASSERT_TRUE(worksheet->optimize_stream != NULL);
    worksheet_write_number(worksheet, 0, 0, 1, NULL);
    fclose(worksheet->optimize_tmpfile);
    worksheet->optimize_tmpfile = NULL;
    worksheet->file = NULL;
    lxw_worksheet_free(worksheet);
}

/* A sink that accepts its first ok calls and fails the rest. */
typedef struct failing_sink {
    int ok;
    int calls;
} failing_sink;

static int
failing_sink_write(void *ctx, const unsigned char *data, size_t len)
{
    failing_sink *sink = (failing_sink *) ctx;

    (void) data;
    (void) len;
    return sink->calls++ < sink->ok ? 0 : -1;
}

/* The sink fails: the stream returns the error, keeps returning it, and
 * calls the sink no more. */
CTEST(worksheet, optimize_deflate_sink_error) {

    failing_sink sink = { 0, 0 };
    lxw_deflate_stream *s = lxw_deflate_stream_new(failing_sink_write, &sink);

    ASSERT_TRUE(s != NULL);
    fputs("hello, world", s->file);
    ASSERT_EQUAL(-1, lxw_deflate_stream_end_segment(s));
    ASSERT_EQUAL(1, sink.calls);
    ASSERT_TRUE(s->error);

    ASSERT_EQUAL(-1, lxw_deflate_stream_finish(s));
    ASSERT_EQUAL(1, sink.calls);

    lxw_deflate_stream_free(s);
}

/* The sink fails while a segment is copied: the splice returns the error
 * and the stream's size leaves the segment out. */
CTEST(worksheet, optimize_deflate_splice_sink_error) {

    failing_sink sink = { 1, 0 };
    FILE *seg = lxw_tmpfile(NULL);
    lxw_deflate_stream *s = lxw_deflate_stream_new(failing_sink_write, &sink);

    ASSERT_TRUE(seg != NULL);
    ASSERT_TRUE(s != NULL);
    fputs("segment", seg);
    fputs("hello", s->file);
    ASSERT_EQUAL(-1, lxw_deflate_stream_splice(s, seg, 0, 7));
    ASSERT_EQUAL(2, sink.calls);
    ASSERT_TRUE(s->error);
    ASSERT_EQUAL(5, (int) s->size);

    ASSERT_EQUAL(-1, lxw_deflate_stream_finish(s));
    ASSERT_EQUAL(2, sink.calls);

    lxw_deflate_stream_free(s);
    fclose(seg);
}

#endif
