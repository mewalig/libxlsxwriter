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
#include "xlsxwriter/shared_strings.h"

/* Write the cells of a constant_memory worksheet that shares strings
 * through sst, and return its assembled XML. */
static char *
_optimize_sst_xml(lxw_sst *sst)
{
    lxw_worksheet_init_data init_data = { 0 };
    lxw_worksheet *worksheet;
    lxw_format *bold = lxw_format_new();
    lxw_rich_string_tuple fragment1 = { NULL, "rich" };
    lxw_rich_string_tuple fragment2 = { NULL, " text" };
    lxw_rich_string_tuple *rich_strings[] = { NULL, NULL, NULL };
    FILE *testfile = lxw_tmpfile(NULL);
    long size;
    char *got;

    rich_strings[0] = &fragment1;
    rich_strings[1] = &fragment2;
    format_set_bold(bold);

    init_data.optimize = LXW_TRUE;
    init_data.sst = sst;
    worksheet = lxw_worksheet_new(&init_data);

    ASSERT_EQUAL(LXW_NO_ERROR,
                 worksheet_write_string(worksheet, 0, 0, "neptune", NULL));
    ASSERT_EQUAL(LXW_NO_ERROR,
                 worksheet_write_string(worksheet, 0, 1, "mars", NULL));
    ASSERT_EQUAL(LXW_NO_ERROR,
                 worksheet_write_string(worksheet, 1, 0, "neptune", NULL));
    ASSERT_EQUAL(LXW_NO_ERROR,
                 worksheet_write_rich_string(worksheet, 2, 0, rich_strings,
                                             NULL));
    lxw_worksheet_write_single_row(worksheet);

    worksheet->file = testfile;
    lxw_worksheet_assemble_xml_file(worksheet);

    fflush(testfile);
    size = ftell(testfile);
    got = calloc((size_t) size + 1, 1);
    rewind(testfile);
    if (got && fread(got, 1, (size_t) size, testfile) != (size_t) size)
        got[0] = '\0';

    fclose(testfile);
    lxw_worksheet_free(worksheet);
    lxw_format_free(bold);
    return got;
}

/* A budget that holds "neptune" only: "neptune" is shared, also after the
 * budget is used, "mars" is inline, and the rich string stays inline. */
CTEST(worksheet, optimize_sst_budget) {

    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune"));
    char *got = _optimize_sst_xml(sst);

    ASSERT_NOT_NULL(got);
    ASSERT_NOT_NULL(strstr(got,
                           "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c>"
                           "<c r=\"B1\" t=\"inlineStr\"><is><t>mars</t></is>"
                           "</c></row>"
                           "<row r=\"2\"><c r=\"A2\" t=\"s\"><v>0</v></c>"
                           "</row>"
                           "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><r>"));
    ASSERT_EQUAL(2, sst->string_count);
    ASSERT_EQUAL(1, sst->unique_count);

    free(got);
    lxw_sst_free(sst);
}

/* Budget 0: every string is inline and the table stays empty. */
CTEST(worksheet, optimize_sst_zero_budget) {

    lxw_sst *sst = lxw_sst_new(0);
    char *got = _optimize_sst_xml(sst);

    ASSERT_NOT_NULL(got);
    ASSERT_NOT_NULL(strstr(got,
                           "<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is>"
                           "<t>neptune</t></is></c>"));
    ASSERT_NULL(strstr(got, "t=\"s\""));
    ASSERT_EQUAL(0, sst->string_count);
    ASSERT_EQUAL(0, sst->unique_count);

    free(got);
    lxw_sst_free(sst);
}

/* A budget with room for everything: plain strings are shared, the rich
 * string stays inline. */
CTEST(worksheet, optimize_sst_rich_inline) {

    lxw_sst *sst = lxw_sst_new(1024 * 1024);
    char *got = _optimize_sst_xml(sst);

    ASSERT_NOT_NULL(got);
    ASSERT_NOT_NULL(strstr(got,
                           "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c>"
                           "<c r=\"B1\" t=\"s\"><v>1</v></c></row>"
                           "<row r=\"2\"><c r=\"A2\" t=\"s\"><v>0</v></c>"
                           "</row>"
                           "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><r>"));
    ASSERT_EQUAL(3, sst->string_count);
    ASSERT_EQUAL(2, sst->unique_count);

    free(got);
    lxw_sst_free(sst);
}

/* Write "Hello" to cell (row, 0) of worksheet with the countdown-th testable
 * allocation failing (0: none), and return the result. */
static lxw_error
_write_failing(lxw_worksheet *worksheet, lxw_row_t row, unsigned countdown)
{
    lxw_error err;

    lxw_test_alloc_fail_countdown = countdown;
    err = worksheet_write_string(worksheet, row, 0, "Hello", NULL);
    lxw_test_alloc_fail_countdown = 0;
    return err;
}

/* A constant_memory worksheet sharing strings through sst. */
static lxw_worksheet *
_optimize_worksheet(lxw_sst *sst)
{
    lxw_worksheet_init_data init_data = { 0 };

    init_data.optimize = LXW_TRUE;
    init_data.sst = sst;
    return lxw_worksheet_new(&init_data);
}

/* Inline string: the copy (allocation 1) or the cell (allocation 2)
 * cannot be allocated, and the write reports it; the next write works. */
CTEST(worksheet, optimize_sst_alloc_inline_fails) {

    lxw_sst *sst = lxw_sst_new(0);
    lxw_worksheet *worksheet = _optimize_worksheet(sst);

    ASSERT_EQUAL(LXW_ERROR_MEMORY_MALLOC_FAILED,
                 _write_failing(worksheet, 0, 1));
    ASSERT_EQUAL(LXW_ERROR_MEMORY_MALLOC_FAILED,
                 _write_failing(worksheet, 0, 2));
    ASSERT_EQUAL(LXW_NO_ERROR, _write_failing(worksheet, 0, 0));

    lxw_worksheet_free(worksheet);
    lxw_sst_free(sst);
}

/* The table cannot allocate an entry: the string is written inline and the
 * table is unchanged. */
CTEST(worksheet, optimize_sst_alloc_entry_fails) {

    lxw_sst *sst = lxw_sst_new(1024 * 1024);
    lxw_worksheet *worksheet = _optimize_worksheet(sst);

    ASSERT_EQUAL(LXW_NO_ERROR, _write_failing(worksheet, 0, 1));
    ASSERT_EQUAL(0, sst->string_count);
    ASSERT_EQUAL(0, sst->unique_count);
    ASSERT_EQUAL(LXW_NO_ERROR, _write_failing(worksheet, 1, 0));
    ASSERT_EQUAL(1, sst->unique_count);

    lxw_worksheet_free(worksheet);
    lxw_sst_free(sst);
}

/* A string found in the table, then its cell cannot be allocated
 * (allocation 1 is the table's next spare element). */
CTEST(worksheet, optimize_sst_alloc_shared_cell_fails) {

    lxw_sst *sst = lxw_sst_new(1024 * 1024);
    lxw_worksheet *worksheet = _optimize_worksheet(sst);

    ASSERT_EQUAL(LXW_NO_ERROR, _write_failing(worksheet, 0, 0));
    ASSERT_EQUAL(LXW_ERROR_MEMORY_MALLOC_FAILED,
                 _write_failing(worksheet, 1, 2));

    lxw_worksheet_free(worksheet);
    lxw_sst_free(sst);
}

/* Without constant_memory a string the table cannot take is an error. */
CTEST(worksheet, sst_alloc_fails_not_optimized) {

    lxw_worksheet_init_data init_data = { 0 };
    lxw_sst *sst = lxw_sst_new(0);
    lxw_worksheet *worksheet;

    init_data.sst = sst;
    worksheet = lxw_worksheet_new(&init_data);

    ASSERT_EQUAL(LXW_ERROR_SHARED_STRING_INDEX_NOT_FOUND,
                 _write_failing(worksheet, 0, 1));
    ASSERT_EQUAL(0, sst->unique_count);

    lxw_worksheet_free(worksheet);
    lxw_sst_free(sst);
}
