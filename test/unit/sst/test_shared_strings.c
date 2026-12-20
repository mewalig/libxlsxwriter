/*
 * Tests for the lib_xlsx_writer library.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org
 *
 */

#include "../ctest.h"
#include "../helper.h"

#include "xlsxwriter/shared_strings.h"

// Test assembling a complete SharedStrings file.
CTEST(sst, sst01) {

    char* got;
    char exp[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"7\" uniqueCount=\"3\">"
          "<si>"
            "<t>neptune</t>"
          "</si>"
          "<si>"
            "<t>mars</t>"
          "</si>"
          "<si>"
            "<t>venus</t>"
          "</si>"
        "</sst>";

    FILE* testfile = lxw_tmpfile(NULL);

    lxw_sst *sst = lxw_sst_new(0);
    sst->file = testfile;

    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "mars", LXW_FALSE);
    lxw_get_sst_index(sst, "mars", LXW_FALSE);
    lxw_get_sst_index(sst, "venus", LXW_FALSE);
    lxw_get_sst_index(sst, "venus", LXW_FALSE);

    lxw_sst_assemble_xml_file(sst);

    RUN_XLSX_STREQ_SHORT(exp, got);

    lxw_sst_free(sst);
}

// Test assembling a complete SharedStrings file.
CTEST(sst, sst02) {

    char* got;
    char exp[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"3\" uniqueCount=\"3\">"
          "<si>"
            "<t>abcdefg</t>"
          "</si>"
          "<si>"
            "<t xml:space=\"preserve\">   abcdefg</t>"
          "</si>"
          "<si>"
            "<t xml:space=\"preserve\">abcdefg   </t>"
          "</si>"
        "</sst>";

    FILE* testfile = lxw_tmpfile(NULL);

    lxw_sst *sst = lxw_sst_new(0);
    sst->file = testfile;

    // Test strings with whitespace that must be preserved.
    lxw_get_sst_index(sst, "abcdefg", LXW_FALSE);
    lxw_get_sst_index(sst, "   abcdefg", LXW_FALSE);
    lxw_get_sst_index(sst, "abcdefg   ", LXW_FALSE);

    lxw_sst_assemble_xml_file(sst);

    RUN_XLSX_STREQ_SHORT(exp, got);

    lxw_sst_free(sst);
}

// An entry that fills the budget exactly is added; the next new string is
// not, and leaves the table unchanged.
CTEST(sst, sst_budget_boundary) {

    uint64_t full = _sst_entry_cost("neptune") + _sst_entry_cost("mars");
    lxw_sst *sst = lxw_sst_new(full);
    struct sst_element *element;

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    element = lxw_get_sst_index(sst, "mars", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(1, element->index);
    ASSERT_TRUE(sst->used_memory == full);

    ASSERT_NULL(lxw_get_sst_index(sst, "venus", LXW_FALSE));
    ASSERT_EQUAL(2, sst->string_count);
    ASSERT_EQUAL(2, sst->unique_count);
    ASSERT_TRUE(sst->used_memory == full);

    lxw_sst_free(sst);
}

// One byte short of an entry: the entry is not added.
CTEST(sst, sst_budget_one_short) {

    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune") - 1);

    ASSERT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    ASSERT_EQUAL(0, sst->string_count);
    ASSERT_EQUAL(0, sst->unique_count);
    ASSERT_TRUE(sst->used_memory == 0);

    lxw_sst_free(sst);
}

// Once the budget is used, a string already in the table is still found,
// and counted as a reference.
CTEST(sst, sst_budget_hit_after_full) {

    char* got;
    char exp[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"4\" uniqueCount=\"2\">"
          "<si>"
            "<t>neptune</t>"
          "</si>"
          "<si>"
            "<t>mars</t>"
          "</si>"
        "</sst>";

    FILE* testfile = lxw_tmpfile(NULL);
    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune")
                               + _sst_entry_cost("mars"));
    struct sst_element *element;

    sst->file = testfile;

    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "mars", LXW_FALSE);
    ASSERT_NULL(lxw_get_sst_index(sst, "venus", LXW_FALSE));

    element = lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(0, element->index);
    element = lxw_get_sst_index(sst, "mars", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(1, element->index);

    lxw_sst_assemble_xml_file(sst);

    RUN_XLSX_STREQ_SHORT(exp, got);

    lxw_sst_free(sst);
}

// used_memory is the sum of the entries' costs, also without a budget, and
// a repeated string adds nothing.
CTEST(sst, sst_used_memory_unbounded) {

    lxw_sst *sst = lxw_sst_new(0);

    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "mars", LXW_FALSE);

    ASSERT_TRUE(sst->used_memory
                == _sst_entry_cost("neptune") + _sst_entry_cost("mars"));
    ASSERT_TRUE(_sst_entry_cost("mars")
                == sizeof(struct sst_element) + sizeof("mars"));
    ASSERT_EQUAL(3, sst->string_count);
    ASSERT_EQUAL(2, sst->unique_count);

    lxw_sst_free(sst);
}

// A budget lowered below used_memory stops new entries; earlier entries
// keep their index.
CTEST(sst, sst_budget_lowered) {

    lxw_sst *sst = lxw_sst_new(0);
    struct sst_element *element;

    lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    lxw_get_sst_index(sst, "mars", LXW_FALSE);
    sst->max_memory = 1;

    ASSERT_NULL(lxw_get_sst_index(sst, "venus", LXW_FALSE));
    element = lxw_get_sst_index(sst, "mars", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(1, element->index);
    ASSERT_EQUAL(3, sst->string_count);
    ASSERT_EQUAL(2, sst->unique_count);

    lxw_sst_free(sst);
}

/* Look up count new strings in a full table. */
static void
_sst_misses(lxw_sst *sst, int count)
{
    char string[32];
    int i;

    for (i = 0; i < count; i++) {
        lxw_snprintf(string, sizeof(string), "new %d", i);
        ASSERT_NULL(lxw_get_sst_index(sst, string, LXW_FALSE));
    }
}

// In a full table a hit ends a run of misses, so lookups go on.
CTEST(sst, sst_miss_run_reset) {

    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune"));

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    _sst_misses(sst, LXW_SST_MISS_RUN_MAX - 1);
    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    _sst_misses(sst, LXW_SST_MISS_RUN_MAX - 1);
    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    ASSERT_EQUAL(3, sst->string_count);

    lxw_sst_free(sst);
}

// LXW_SST_MISS_RUN_MAX misses in a row stop lookups in a full table. Once
// stopped, a string between probes is neither looked up nor added, also
// when it would fit.
CTEST(sst, sst_miss_run_latch) {

    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune"));

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    _sst_misses(sst, LXW_SST_MISS_RUN_MAX);
    ASSERT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    ASSERT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    ASSERT_EQUAL(1, sst->string_count);

    sst->max_memory = 0;
    ASSERT_NULL(lxw_get_sst_index(sst, "mars", LXW_FALSE));
    ASSERT_EQUAL(1, sst->unique_count);

    lxw_sst_free(sst);
}

/* Look up string count times in a table whose lookups have stopped, and
 * check that none of them is a probe. */
static void
_sst_between_probes(lxw_sst *sst, const char *string, int count)
{
    int i;

    for (i = 0; i < count; i++)
        ASSERT_NULL(lxw_get_sst_index(sst, string, LXW_FALSE));
}

// Once lookups have stopped, every LXW_SST_LATCH_PROBE_INTERVAL-th string
// is still looked up. A probe that misses keeps them stopped; a probe that
// hits opens a window, and a hit in the window starts lookups again.
CTEST(sst, sst_latch_probe) {

    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune"));
    struct sst_element *element;

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    _sst_misses(sst, LXW_SST_MISS_RUN_MAX);

    _sst_between_probes(sst, "neptune", LXW_SST_LATCH_PROBE_INTERVAL - 1);
    ASSERT_NULL(lxw_get_sst_index(sst, "venus", LXW_FALSE));
    ASSERT_TRUE(sst->miss_run == LXW_SST_MISS_RUN_MAX);

    _sst_between_probes(sst, "neptune", LXW_SST_LATCH_PROBE_INTERVAL - 1);
    element = lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(0, element->index);
    ASSERT_TRUE(sst->miss_run
                == LXW_SST_MISS_RUN_MAX - LXW_SST_LATCH_PROBE_INTERVAL);
    ASSERT_EQUAL(2, sst->string_count);

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    ASSERT_TRUE(sst->miss_run == 0);
    ASSERT_EQUAL(3, sst->string_count);
    ASSERT_EQUAL(1, sst->unique_count);

    lxw_sst_free(sst);
}

// LXW_SST_LATCH_PROBE_INTERVAL misses after a probe hit stop lookups again.
CTEST(sst, sst_latch_probe_window) {

    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune"));

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    _sst_misses(sst, LXW_SST_MISS_RUN_MAX);
    _sst_between_probes(sst, "neptune", LXW_SST_LATCH_PROBE_INTERVAL - 1);
    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));

    _sst_misses(sst, LXW_SST_LATCH_PROBE_INTERVAL);
    ASSERT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    ASSERT_EQUAL(2, sst->string_count);

    lxw_sst_free(sst);
}

// A string repeated with a period that is a multiple of the probe interval
// and longer than LXW_SST_MISS_RUN_MAX, first met at a probe: every repeat
// is found, and each opens only a window of lookups, so the table stays
// stopped for the rest of the period.
CTEST(sst, sst_latch_periodic_repeat) {

    enum { PERIOD = LXW_SST_LATCH_PROBE_INTERVAL
                    * (LXW_SST_MISS_RUN_MAX / LXW_SST_LATCH_PROBE_INTERVAL + 2),
           FIRST = LXW_SST_MISS_RUN_MAX + LXW_SST_LATCH_PROBE_INTERVAL,
           REPEATS = 8 };
    lxw_sst *sst = lxw_sst_new(_sst_entry_cost("neptune"));
    char string[32];
    int k, repeats = 0, hits = 0, lookups_after_latch = 0;

    ASSERT_TRUE(PERIOD > LXW_SST_MISS_RUN_MAX);
    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));

    for (k = 1; k <= FIRST + (REPEATS - 1) * PERIOD; k++) {
        if (k > LXW_SST_MISS_RUN_MAX && sst->miss_run < LXW_SST_MISS_RUN_MAX)
            lookups_after_latch++;

        if (k >= FIRST && (k - FIRST) % PERIOD == 0) {
            repeats++;
            if (lxw_get_sst_index(sst, "neptune", LXW_FALSE))
                hits++;
        }
        else {
            lxw_snprintf(string, sizeof(string), "new %d", k);
            ASSERT_NULL(lxw_get_sst_index(sst, string, LXW_FALSE));
        }
    }

    ASSERT_EQUAL(REPEATS, repeats);
    ASSERT_EQUAL(REPEATS, hits);
    ASSERT_TRUE(lookups_after_latch
                <= REPEATS * LXW_SST_LATCH_PROBE_INTERVAL);

    lxw_sst_free(sst);
}

/* Stop lookups in a table with room for short strings, then make the next
 * probe a short new string whose fail_at-th allocation fails. */
static void
_sst_probe_alloc_fails(unsigned fail_at)
{
    lxw_sst *sst = lxw_sst_new(3 * _sst_entry_cost("Y"));
    char string[128];
    int i;

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "Y", LXW_FALSE));
    for (i = 0; i < LXW_SST_MISS_RUN_MAX; i++) {
        lxw_snprintf(string, sizeof(string), "%0100d", i);
        ASSERT_NULL(lxw_get_sst_index(sst, string, LXW_FALSE));
    }
    _sst_between_probes(sst, "Y", LXW_SST_LATCH_PROBE_INTERVAL - 1);

    lxw_test_alloc_fail_countdown = fail_at;
    ASSERT_NULL(lxw_get_sst_index(sst, "Q", LXW_FALSE));
    lxw_test_alloc_fail_countdown = 0;
    ASSERT_TRUE(sst->miss_run == LXW_SST_MISS_RUN_MAX);
    ASSERT_NULL(lxw_get_sst_index(sst, "Y", LXW_FALSE));
    ASSERT_EQUAL(1, sst->unique_count);

    lxw_sst_free(sst);
}

// A probe whose element or string copy cannot be allocated counts as a probe
// miss: lookups stay stopped.
CTEST(sst, sst_probe_alloc_fails) {

    /* Allocation 1 is the element, 2 the string copy. */
    _sst_probe_alloc_fails(1);
    _sst_probe_alloc_fails(2);
}

/* Look up the i-th 100-character string, too long to fit in the table. */
static void
_sst_long_miss(lxw_sst *sst, int i)
{
    char string[128];

    lxw_snprintf(string, sizeof(string), "%0100d", i);
    ASSERT_NULL(lxw_get_sst_index(sst, string, LXW_FALSE));
}

// A hit or a new entry while the table has room for short strings ends a
// run of misses.
CTEST(sst, sst_insert_path_resets_miss_run) {

    lxw_sst *sst = lxw_sst_new(3 * _sst_entry_cost("Y"));
    int i, found = 0;

    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "Y", LXW_FALSE));
    for (i = 0; i < LXW_SST_MISS_RUN_MAX - 1; i++)
        _sst_long_miss(sst, i);
    ASSERT_NOT_NULL(lxw_get_sst_index(sst, "Z", LXW_FALSE));
    ASSERT_TRUE(sst->miss_run == 0);

    /* "Y" would fit, so its lookup takes the insert path. */
    for (i = 0; i < 2 * LXW_SST_MISS_RUN_MAX; i++) {
        if (lxw_get_sst_index(sst, "Y", LXW_FALSE))
            found++;
        _sst_long_miss(sst, i);
    }
    ASSERT_EQUAL(2 * LXW_SST_MISS_RUN_MAX, found);

    lxw_sst_free(sst);
}

// The element for a new string cannot be allocated: NULL, and the table is
// unchanged and still usable.
CTEST(sst, sst_alloc_element_fails) {

    lxw_sst *sst = lxw_sst_new(0);
    struct sst_element *element;

    lxw_test_alloc_fail_countdown = 1;
    ASSERT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    lxw_test_alloc_fail_countdown = 0;
    ASSERT_EQUAL(0, sst->string_count);
    ASSERT_EQUAL(0, sst->unique_count);
    ASSERT_TRUE(sst->used_memory == 0);

    element = lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(0, element->index);
    ASSERT_EQUAL(1, sst->unique_count);

    lxw_sst_free(sst);
}

// The copy of a new string cannot be allocated: NULL, the entry leaves the
// tree, and the same string later becomes a real entry.
CTEST(sst, sst_alloc_string_fails) {

    lxw_sst *sst = lxw_sst_new(0);
    struct sst_element *element;

    /* Allocation 1 is the element, 2 the string copy. */
    lxw_test_alloc_fail_countdown = 2;
    ASSERT_NULL(lxw_get_sst_index(sst, "neptune", LXW_FALSE));
    lxw_test_alloc_fail_countdown = 0;
    ASSERT_EQUAL(0, sst->string_count);
    ASSERT_EQUAL(0, sst->unique_count);
    ASSERT_TRUE(sst->used_memory == 0);

    element = lxw_get_sst_index(sst, "neptune", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(0, element->index);
    element = lxw_get_sst_index(sst, "mars", LXW_FALSE);
    ASSERT_NOT_NULL(element);
    ASSERT_EQUAL(1, element->index);
    ASSERT_EQUAL(2, sst->string_count);
    ASSERT_EQUAL(2, sst->unique_count);

    lxw_sst_free(sst);
}
