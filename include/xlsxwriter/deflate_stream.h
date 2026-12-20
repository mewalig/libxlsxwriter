/*
 * libxlsxwriter
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org. See LICENSE.txt.
 *
 * deflate_stream - a FILE whose text is deflated, as it is written, into a
 * sink. constant_memory mode writes each worksheet's rows through one into a
 * temporary file, and the packager writes each constant_memory worksheet's
 * XML and the shared string table through another into its zip entry, so
 * that neither is staged uncompressed.
 *
 * The output is raw deflate data (no zlib or gzip wrapper) in segments. A
 * segment ends byte-aligned without a final block, so segments made by
 * different streams can be joined: lxw_deflate_stream_splice() copies a
 * finished segment of one stream into another, and
 * lxw_deflate_stream_finish() writes the final block.
 */
#ifndef __LXW_DEFLATE_STREAM_H__
#define __LXW_DEFLATE_STREAM_H__

#include <stdint.h>
#include "common.h"

#ifdef LXW_HAS_DEFLATE_STREAM

#include <stdio.h>
#include <zlib.h>

/* Size of the buffer each stream deflates into, and of the FILE's buffer. */
#define LXW_DEFLATE_STREAM_BUFSIZE 65536
/* zlib's memory level for the streams: minizip's DEF_MEM_LEVEL. */
#define LXW_DEFLATE_STREAM_MEM_LEVEL 8
/* Size of each of lxw_deflate_inflate_file()'s two stack buffers. */
#define LXW_DEFLATE_INFLATE_BUFSIZE 4096

/* Write len bytes of deflated data; return 0 on success. */
typedef int (*lxw_deflate_sink) (void *ctx, const unsigned char *data,
                                 size_t len);

typedef struct lxw_deflate_stream {
    /* Text written here is deflated into the sink. */
    FILE *file;
    lxw_deflate_sink sink;
    void *sink_ctx;
    z_stream zs;
    /* CRC-32 and size of the uncompressed text so far, spliced segments
     * included. */
    uLong crc;
    uint64_t size;
    /* Set by the first failure of zlib, the sink or a splice. */
    uint8_t error;
    unsigned char out[LXW_DEFLATE_STREAM_BUFSIZE];
} lxw_deflate_stream;

/* Open a stream that deflates into sink(ctx, ...); NULL on failure. */
lxw_deflate_stream *lxw_deflate_stream_new(lxw_deflate_sink sink, void *ctx);

/* End the current segment: deflate all text written so far and align the
 * output to a byte, then start a new segment. Return 0 on success. */
int lxw_deflate_stream_end_segment(lxw_deflate_stream *self);

/* End the current segment, then copy the segment held in seg (a file
 * written by lxw_deflate_sink_file from another stream that has ended that
 * segment, whose text had the given CRC-32 and size) to the sink. Return 0
 * on success. */
int lxw_deflate_stream_splice(lxw_deflate_stream *self, FILE *seg,
                              uLong seg_crc, uint64_t seg_size);

/* Deflate all text written so far and write the final block. Return 0 on
 * success. */
int lxw_deflate_stream_finish(lxw_deflate_stream *self);

/* Close the FILE and free the stream. Text written since the last
 * lxw_deflate_stream_finish() is discarded. */
void lxw_deflate_stream_free(lxw_deflate_stream *self);

/* Inflate the segments held in seg (see lxw_deflate_stream_splice()) and
 * write the text to out. Return 0 on success. */
int lxw_deflate_inflate_file(FILE *seg, FILE *out);

/* A sink that appends to the FILE * given as ctx. */
int lxw_deflate_sink_file(void *ctx, const unsigned char *data, size_t len);

#endif /* LXW_HAS_DEFLATE_STREAM */

#endif /* __LXW_DEFLATE_STREAM_H__ */
