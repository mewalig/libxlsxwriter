/*
 * libxlsxwriter
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org. See LICENSE.txt.
 *
 * shared_strings - A libxlsxwriter library for creating Excel XLSX
 *                  sst files.
 *
 */
#ifndef __LXW_SST_H__
#define __LXW_SST_H__

#include <string.h>
#include <stdint.h>

#include "common.h"

/* Define a tree.h RB structure for storing shared strings. */
RB_HEAD(sst_rb_tree, sst_element);

/* Define a queue.h structure for storing shared strings in insertion order. */
STAILQ_HEAD(sst_order_list, sst_element);

/* Wrapper around RB_GENERATE_STATIC from tree.h to avoid unused function
 * warnings and to avoid portability issues with the _unused attribute. */
#define LXW_RB_GENERATE_ELEMENT(name, type, field, cmp) \
    RB_GENERATE_INSERT_COLOR(name, type, field, static) \
    RB_GENERATE_INSERT(name, type, field, cmp, static)  \
    RB_GENERATE_FIND(name, type, field, cmp, static)  \
    RB_GENERATE_REMOVE_COLOR(name, type, field, static) \
    RB_GENERATE_REMOVE(name, type, field, static)       \
    /* Add unused struct to allow adding a semicolon */ \
    struct lxw_rb_generate_element{int unused;}

/* Consecutive failed lookups, with no room for new entries, after which the
 * table stops looking strings up. */
#define LXW_SST_MISS_RUN_MAX 4096

/* Once lookups have stopped, every this-many-th string is still looked up
 * (a probe); a probe hit opens a window of this many lookups. Prime, so a
 * repeat every n columns does not alias with the probes. */
#define LXW_SST_LATCH_PROBE_INTERVAL 61

#if LXW_SST_LATCH_PROBE_INTERVAL > LXW_SST_MISS_RUN_MAX
#error "LXW_SST_LATCH_PROBE_INTERVAL must not exceed LXW_SST_MISS_RUN_MAX"
#endif

/*
 * Elements of the SST table. They contain pointers to allow them to
 * be stored in a RB tree and also pointers to track the insertion order
 * in a separate list.
 */
struct sst_element {
    uint32_t index;
    char *string;
    uint8_t is_rich_string;

    STAILQ_ENTRY (sst_element) sst_order_pointers;
    RB_ENTRY (sst_element) sst_tree_pointers;
};

/*
 * Struct to represent a sst.
 */
typedef struct lxw_sst {
    FILE *file;

    uint32_t string_count;
    uint32_t unique_count;
    /* Budget for used_memory in bytes; 0 = unbounded. */
    uint64_t max_memory;
    /* Sum over the entries of _sst_entry_cost(): element and string bytes,
     * without allocator overhead. */
    uint64_t used_memory;

    struct sst_order_list *order_list;
    struct sst_rb_tree *rb_tree;

    /* Element for the next new string; its string is never owned. */
    struct sst_element *spare;

    /* Lookups in a row that found nothing while there was no room for a
     * new entry. From LXW_SST_MISS_RUN_MAX lookups stop, and miss_run counts
     * up to the next probe (LXW_SST_LATCH_PROBE_INTERVAL). A probe hit sets
     * it to LXW_SST_MISS_RUN_MAX - LXW_SST_LATCH_PROBE_INTERVAL, a window in
     * which LXW_SST_LATCH_PROBE_INTERVAL misses stop lookups again; a probe
     * whose allocation fails counts as a probe miss. Any
     * other hit, a new entry or workbook_set_sst_memory() resets it to 0. */
    uint32_t miss_run;

} lxw_sst;

/* *INDENT-OFF* */
#ifdef __cplusplus
extern "C" {
#endif
/* *INDENT-ON* */

lxw_sst *lxw_sst_new(uint64_t max_memory);
void lxw_sst_free(lxw_sst *sst);

/* The entry for string, added if it is new. NULL, with the table unchanged,
 * when memory runs out, when string's entry would take used_memory past a
 * nonzero max_memory and string is new, or when lookups have stopped and
 * string is not a probe (see miss_run). */
struct sst_element *lxw_get_sst_index(lxw_sst *sst, const char *string,
                                      uint8_t is_rich_string);
void lxw_sst_assemble_xml_file(lxw_sst *self);

/* Declarations required for unit testing. */
#ifdef TESTING

STATIC void _sst_xml_declaration(lxw_sst *self);
STATIC uint64_t _sst_entry_cost(const char *string);

#endif /* TESTING */

/* *INDENT-OFF* */
#ifdef __cplusplus
}
#endif
/* *INDENT-ON* */

#endif /* __LXW_SST_H__ */
