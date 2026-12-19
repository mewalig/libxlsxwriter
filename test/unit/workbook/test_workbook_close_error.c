/*
 * Tests for the lib_xlsx_writer library.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include <stdio.h>

#include "../ctest.h"
#include "../helper.h"

#include "xlsxwriter/workbook.h"

#define CLOSE_ERROR_XLSM "test_workbook_close_error.xlsm"
#define CLOSE_ERROR_VBA  "test_workbook_close_error.bin"

/* A zip's end of central directory record: its size without a comment,
 * and its signature. */
#define ZIP_EOCD_SIZE 22
#define ZIP_EOCD_SIG  "PK\x05\x06"

/* Packaging fails part way, at the VBA project: workbook_close() returns
 * the error and still closes the zip, which ends in its central directory. */
CTEST(workbook, close_error_closes_zip) {

    lxw_workbook *workbook;
    FILE *file;
    unsigned char eocd[ZIP_EOCD_SIZE];

    file = fopen(CLOSE_ERROR_VBA, "wb");
    ASSERT_NOT_NULL(file);
    fputc(0, file);
    fclose(file);

    workbook = workbook_new(CLOSE_ERROR_XLSM);
    ASSERT_NOT_NULL(workbook);
    ASSERT_NOT_NULL(workbook_add_worksheet(workbook, NULL));
    ASSERT_EQUAL(LXW_NO_ERROR,
                 workbook_add_vba_project(workbook, CLOSE_ERROR_VBA));
    remove(CLOSE_ERROR_VBA);
    ASSERT_EQUAL(LXW_ERROR_CREATING_TMPFILE, workbook_close(workbook));

    file = fopen(CLOSE_ERROR_XLSM, "rb");
    ASSERT_NOT_NULL(file);
    ASSERT_EQUAL(0, fseek(file, -ZIP_EOCD_SIZE, SEEK_END));
    ASSERT_EQUAL(ZIP_EOCD_SIZE, (int) fread(eocd, 1, sizeof(eocd), file));
    fclose(file);
    remove(CLOSE_ERROR_XLSM);
    ASSERT_DATA((const unsigned char *) ZIP_EOCD_SIG, 4, eocd, 4);
}
