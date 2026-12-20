/*
 * Tests for the lib_xlsx_writer library.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include "../ctest.h"
#include "../helper.h"

#include "xlsxwriter/workbook.h"
#include "xlsxwriter/shared_strings.h"

#define SST_BYTES 4096

/* constant_memory: the option and the setter set the budget. */
CTEST(workbook, sst_memory_constant_memory) {

    lxw_workbook_options options = { LXW_TRUE, SST_BYTES, NULL, LXW_FALSE };
    lxw_workbook *workbook = workbook_new_opt(NULL, &options);

    ASSERT_TRUE(workbook->sst->max_memory == SST_BYTES);
    ASSERT_EQUAL(LXW_NO_ERROR, workbook_set_sst_memory(workbook, 1));
    ASSERT_TRUE(workbook->sst->max_memory == 1);

    lxw_workbook_free(workbook);
}

/* The setter starts lookups again in a table whose lookups have stopped, so
 * a raised budget takes the next new string. */
CTEST(workbook, sst_memory_setter_restarts_lookups) {

    lxw_workbook_options options = { LXW_TRUE, 1, NULL, LXW_FALSE };
    lxw_workbook *workbook = workbook_new_opt(NULL, &options);
    struct sst_element *element;

    workbook->sst->miss_run = LXW_SST_MISS_RUN_MAX;
    ASSERT_EQUAL(LXW_NO_ERROR, workbook_set_sst_memory(workbook, SST_BYTES));
    element = lxw_get_sst_index(workbook->sst, "mars", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(0, element->index);

    lxw_workbook_free(workbook);
}

/* Without constant_memory the table is unbounded: the option and the
 * setter are ignored. */
CTEST(workbook, sst_memory_ignored) {

    lxw_workbook_options options = { LXW_FALSE, SST_BYTES, NULL, LXW_FALSE };
    lxw_workbook *workbook = workbook_new_opt(NULL, &options);

    ASSERT_TRUE(workbook->sst->max_memory == 0);
    ASSERT_EQUAL(LXW_NO_ERROR, workbook_set_sst_memory(workbook, 1));
    ASSERT_TRUE(workbook->sst->max_memory == 0);

    lxw_workbook_free(workbook);
}
