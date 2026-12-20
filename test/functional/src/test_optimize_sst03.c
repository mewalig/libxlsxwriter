/*****************************************************************************
 * Test cases for libxlsxwriter.
 *
 * Test that the shared string table of a constant_memory workbook is
 * written without an uncompressed temporary copy: the process may write no
 * file larger than SST_FILE_CAP, while the table's XML is larger.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include "xlsxwriter.h"

#ifdef LXW_HAS_DEFLATE_STREAM
#include <signal.h>
#include <sys/resource.h>
#endif

/* Keep in step with test_optimize_sst.py. */
#define SST_FILE_CAP   (1024 * 1024)
#define SST_ROWS       20000
#define SST_PAD        "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx" \
                       "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx" \
                       "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx" \
                       "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"

int main() {

    lxw_workbook_options options = {.constant_memory = LXW_TRUE,
                                    .sst_memory = 64 * 1024 * 1024,
                                    .tmpdir = NULL, .use_zip64 = LXW_FALSE};
    lxw_workbook  *workbook;
    lxw_worksheet *worksheet;
    char string[256];
    lxw_row_t row;

#ifdef LXW_HAS_DEFLATE_STREAM
    struct rlimit cap = { SST_FILE_CAP, SST_FILE_CAP };

    /* A write past the cap fails with EFBIG instead of a signal. */
    signal(SIGXFSZ, SIG_IGN);
    if (setrlimit(RLIMIT_FSIZE, &cap))
        return 1;
#endif

    workbook  = workbook_new_opt("test_optimize_sst03.xlsx", &options);
    worksheet = workbook_add_worksheet(workbook, NULL);

    for (row = 0; row < SST_ROWS; row++) {
        lxw_snprintf(string, sizeof(string), "%06d %s", (int) row, SST_PAD);
        worksheet_write_string(worksheet, row, 0, string, NULL);
    }

    return workbook_close(workbook);
}
