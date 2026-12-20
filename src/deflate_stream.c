/*****************************************************************************
 * deflate_stream - a FILE whose text is deflated into a sink as it is
 * written. See deflate_stream.h.
 *
 * Used in conjunction with the libxlsxwriter library.
 *
 * Copyright 2014-2020, John McNamara, jmcnamara@cpan.org. See LICENSE.txt.
 *
 */

/* fopencookie() and funopen() are extensions to ISO C. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "xlsxwriter/deflate_stream.h"

#ifdef LXW_HAS_DEFLATE_STREAM

/* Pass the deflate output buffer to the sink once it holds any data. */
STATIC int
_drain(lxw_deflate_stream *self)
{
    size_t len = sizeof(self->out) - self->zs.avail_out;

    if (len && !self->error && self->sink(self->sink_ctx, self->out, len))
        self->error = LXW_TRUE;

    self->zs.next_out = self->out;
    self->zs.avail_out = sizeof(self->out);
    return self->error ? -1 : 0;
}

/* Run deflate() with the given flush. Z_NO_FLUSH: consume all input, passing
 * the output buffer to the sink each time it fills. Z_SYNC_FLUSH and
 * Z_FINISH: also write all pending output (the end of the stream, for
 * Z_FINISH), which takes another call whenever deflate() fills the buffer. */
STATIC int
_deflate(lxw_deflate_stream *self, int flush)
{
    int rc;
    int full;

    for (;;) {
        rc = deflate(&self->zs, flush);
        if (rc == Z_STREAM_ERROR) {
            self->error = LXW_TRUE;
            return -1;
        }
        full = self->zs.avail_out == 0;
        if (flush == Z_NO_FLUSH) {
            if (!full)
                return 0;
            if (_drain(self))
                return -1;
        }
        else {
            if (_drain(self))
                return -1;
            if (!full && (flush != Z_FINISH || rc == Z_STREAM_END))
                return 0;
        }
    }
}

/* The FILE's write function: deflate len bytes of text. */
STATIC int
_write(lxw_deflate_stream *self, const char *buf, size_t len)
{
    if (self->error)
        return -1;
    /* musl's fflush() calls the write function with (NULL, 0), and
     * crc32(crc, NULL, 0) returns 0 rather than crc. */
    if (!len)
        return 0;
    self->crc = crc32(self->crc, (const Bytef *) buf, (uInt) len);
    self->size += len;
    self->zs.next_in = (Bytef *) buf;
    self->zs.avail_in = (uInt) len;
    if (_deflate(self, Z_NO_FLUSH))
        return -1;
    return 0;
}

#ifdef LXW_COOKIE_FUNOPEN
STATIC int
_cookie_write(void *cookie, const char *buf, int len)
{
    if (len < 0)
        return -1;
    return _write((lxw_deflate_stream *) cookie, buf, (size_t) len) ? -1 : len;
}
#else
STATIC ssize_t
_cookie_write(void *cookie, const char *buf, size_t len)
{
    /* A large fwrite() can bypass stdio's buffer and pass its whole length
     * here; _write() takes at most UINT_MAX bytes, which no worksheet or
     * shared string write reaches. */
    if (len > UINT_MAX)
        return -1;
    return _write((lxw_deflate_stream *) cookie, buf, len) ? -1 : (ssize_t) len;
}
#endif

lxw_deflate_stream *
lxw_deflate_stream_new(lxw_deflate_sink sink, void *ctx)
{
    lxw_deflate_stream *self = calloc(1, sizeof(*self));
#ifdef LXW_COOKIE_FOPENCOOKIE
    cookie_io_functions_t io;
#endif

    if (!self)
        return NULL;

    self->sink = sink;
    self->sink_ctx = ctx;
    self->crc = crc32(0L, Z_NULL, 0);
    self->zs.next_out = self->out;
    self->zs.avail_out = sizeof(self->out);
    /* Raw deflate, as a zip entry holds it, at the packager's settings. */
    if (deflateInit2(&self->zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
                     -MAX_WBITS, LXW_DEFLATE_STREAM_MEM_LEVEL,
                     Z_DEFAULT_STRATEGY) != Z_OK) {
        free(self);
        return NULL;
    }

#ifdef LXW_COOKIE_FUNOPEN
    self->file = funopen(self, NULL, _cookie_write, NULL, NULL);
#else
    memset(&io, 0, sizeof(io));
    io.write = _cookie_write;
    self->file = fopencookie(self, "w", io);
#endif
    if (!self->file
        || setvbuf(self->file, NULL, _IOFBF, LXW_DEFLATE_STREAM_BUFSIZE)) {
        if (self->file)
            fclose(self->file);
        deflateEnd(&self->zs);
        free(self);
        return NULL;
    }

    return self;
}

int
lxw_deflate_stream_end_segment(lxw_deflate_stream *self)
{
    if (fflush(self->file) || self->error)
        return -1;
    self->zs.next_in = Z_NULL;
    self->zs.avail_in = 0;
    if (_deflate(self, Z_SYNC_FLUSH))
        return -1;
    /* The next segment refers back to nothing before it. */
    if (deflateReset(&self->zs) != Z_OK) {
        self->error = LXW_TRUE;
        return -1;
    }
    return 0;
}

/* CRC-32 of a followed by b, where b holds b_size bytes. */
STATIC int
_crc_combine(uLong crc_a, uLong crc_b, uint64_t b_size, uLong *crc)
{
    if (sizeof(z_off_t) >= sizeof(uint64_t) || b_size <= LONG_MAX) {
        *crc = crc32_combine(crc_a, crc_b, (z_off_t) b_size);
        return 0;
    }
#ifdef Z_WANT64
    if (b_size <= INT64_MAX) {
        *crc = crc32_combine64(crc_a, crc_b, (z_off64_t) b_size);
        return 0;
    }
#endif
    return -1;
}

int
lxw_deflate_stream_splice(lxw_deflate_stream *self, FILE *seg,
                          uLong seg_crc, uint64_t seg_size)
{
    size_t got;

    if (lxw_deflate_stream_end_segment(self))
        return -1;

    if (fflush(seg) || fseek(seg, 0L, SEEK_SET)) {
        self->error = LXW_TRUE;
        return -1;
    }
    while ((got = fread(self->out, 1, sizeof(self->out), seg)) > 0) {
        if (self->sink(self->sink_ctx, self->out, got)) {
            self->error = LXW_TRUE;
            return -1;
        }
    }
    if (ferror(seg) || _crc_combine(self->crc, seg_crc, seg_size, &self->crc)) {
        self->error = LXW_TRUE;
        return -1;
    }
    self->size += seg_size;
    return 0;
}

int
lxw_deflate_stream_finish(lxw_deflate_stream *self)
{
    if (fflush(self->file) || self->error)
        return -1;
    self->zs.next_in = Z_NULL;
    self->zs.avail_in = 0;
    return _deflate(self, Z_FINISH);
}

void
lxw_deflate_stream_free(lxw_deflate_stream *self)
{
    FILE *file;

    if (!self)
        return;

    /* fclose() flushes the FILE's buffer: with error set, _write()
     * discards that text. */
    file = self->file;
    self->error = LXW_TRUE;
    if (file)
        fclose(file);
    deflateEnd(&self->zs);
    free(self);
}

int
lxw_deflate_inflate_file(FILE *seg, FILE *out)
{
    unsigned char in[LXW_DEFLATE_INFLATE_BUFSIZE];
    unsigned char text[LXW_DEFLATE_INFLATE_BUFSIZE];
    z_stream zs;
    size_t got;
    int rc = Z_OK;
    int failed = 0;

    memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
        return -1;
    if (fflush(seg) || fseek(seg, 0L, SEEK_SET))
        failed = 1;

    while (!failed && rc != Z_STREAM_END
           && (got = fread(in, 1, sizeof(in), seg)) > 0) {
        zs.next_in = in;
        zs.avail_in = (uInt) got;
        do {
            zs.next_out = text;
            zs.avail_out = sizeof(text);
            rc = inflate(&zs, Z_NO_FLUSH);
            /* Segments end without a final block: Z_BUF_ERROR there only
             * says that inflate() wants more input. */
            if (rc != Z_OK && rc != Z_STREAM_END && rc != Z_BUF_ERROR)
                failed = 1;
            else if (fwrite(text, 1, sizeof(text) - zs.avail_out, out)
                     != sizeof(text) - zs.avail_out)
                failed = 1;
        } while (!failed && zs.avail_out == 0);
    }
    if (ferror(seg))
        failed = 1;

    inflateEnd(&zs);
    return failed ? -1 : 0;
}

int
lxw_deflate_sink_file(void *ctx, const unsigned char *data, size_t len)
{
    return fwrite(data, 1, len, (FILE *) ctx) == len ? 0 : -1;
}

#endif /* LXW_HAS_DEFLATE_STREAM */
