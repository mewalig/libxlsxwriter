/*****************************************************************************
 * Test cases for libxlsxwriter.
 *
 * Test that sst_memory is ignored without constant_memory.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include "xlsxwriter.h"

int main() {

    lxw_workbook_options options = {.constant_memory = LXW_FALSE,
                                    .sst_memory = 1, .tmpdir = NULL,
                                    .use_zip64 = LXW_FALSE};

    lxw_workbook  *workbook  = workbook_new_opt("test_optimize_sst02.xlsx", &options);
    lxw_worksheet *worksheet = workbook_add_worksheet(workbook, NULL);

    workbook_set_sst_memory(workbook, 1);

    worksheet_write_string(worksheet, 0, 0, "Hello", NULL);
    worksheet_write_number(worksheet, 1, 0, 123,     NULL);

    return workbook_close(workbook);
}
