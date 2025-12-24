/*
 * rastertoricohjbig - CUPS Raster to Ricoh GDI/JBIG filter
 *
 * Accepts CUPS raster input and outputs PJL-wrapped JBIG data
 * for Ricoh Aficio SP 201 and similar GDI printers.
 *
 * Uses libjbig for JBIG encoding.
 * Compile: cc -o rastertoricohjbig rastertoricohjbig.c -lcups -ljbig
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <ctype.h>
#include <cups/cups.h>
#include <cups/raster.h>
#include <jbig.h>

typedef struct {
    unsigned char *data;
    size_t size;
    size_t capacity;
} jbig_buffer_t;

static void jbig_buffer_init(jbig_buffer_t *buf) {
    buf->capacity = 65536;
    buf->data = malloc(buf->capacity);
    buf->size = 0;
}

static void jbig_buffer_append(jbig_buffer_t *buf, unsigned char *data, size_t len) {
    while (buf->size + len > buf->capacity) {
        buf->capacity *= 2;
        buf->data = realloc(buf->data, buf->capacity);
    }
    memcpy(buf->data + buf->size, data, len);
    buf->size += len;
}

static void jbig_buffer_free(jbig_buffer_t *buf) {
    free(buf->data);
    buf->data = NULL;
    buf->size = buf->capacity = 0;
}

static void jbig_output_callback(unsigned char *data, size_t len, void *user) {
    jbig_buffer_t *buf = (jbig_buffer_t *)user;
    jbig_buffer_append(buf, data, len);
}

int main(int argc, char *argv[]) {
    cups_raster_t *ras;
    cups_page_header2_t header;
    unsigned char *line = NULL;
    unsigned char *page_data = NULL;
    int page = 0;

    /* CUPS filter arguments */
    char *user = argc > 2 ? argv[2] : "unknown";
    char *options = argc > 5 ? argv[5] : "";

    /* Parse options */
    char pagesize[32] = "A4";
    char resolution[32] = "600";
    char mediasource[32] = "TRAY1";

    char *opts_copy = strdup(options);
    char *opt = strtok(opts_copy, " ");
    while (opt) {
        if (strncmp(opt, "PageSize=", 9) == 0) {
            strncpy(pagesize, opt + 9, sizeof(pagesize) - 1);
            for (char *p = pagesize; *p; p++) *p = toupper(*p);
        } else if (strncmp(opt, "Resolution=", 11) == 0) {
            strncpy(resolution, opt + 11, sizeof(resolution) - 1);
            char *dpi = strstr(resolution, "dpi");
            if (dpi) *dpi = '\0';
        } else if (strncmp(opt, "InputSlot=", 10) == 0) {
            strncpy(mediasource, opt + 10, sizeof(mediasource) - 1);
        }
        opt = strtok(NULL, " ");
    }
    free(opts_copy);

    /* Strip x600 suffix if present */
    char *x600 = strstr(resolution, "x600");
    if (x600) *x600 = '\0';

    /* Open raster input */
    ras = cupsRasterOpen(0, CUPS_RASTER_READ);
    if (!ras) {
        fprintf(stderr, "ERROR: Failed to open raster input\n");
        return 1;
    }

    /* Output PJL header */
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y/%m/%d %H:%M:%S", t);

    printf("\x1b%%-12345X@PJL\r\n");
    printf("@PJL SET TIMESTAMP=%s\r\n", timestamp);
    printf("@PJL SET FILENAME=Document\r\n");
    printf("@PJL SET COMPRESS=JBIG\r\n");
    printf("@PJL SET USERNAME=%s\r\n", user);
    printf("@PJL SET COVER=OFF\r\n");
    printf("@PJL SET HOLD=OFF\r\n");

    /* Process each page */
    while (cupsRasterReadHeader2(ras, &header)) {
        page++;

        if (header.cupsBytesPerLine == 0 || header.cupsHeight == 0) {
            fprintf(stderr, "ERROR: Invalid page dimensions on page %d\n", page);
            continue;
        }

        fprintf(stderr, "DEBUG: Page %d: %ux%u, %u bpp, %u bytes/line\n",
                page, header.cupsWidth, header.cupsHeight,
                header.cupsBitsPerPixel, header.cupsBytesPerLine);

        /* Allocate line buffer */
        line = realloc(line, header.cupsBytesPerLine);
        if (!line) {
            fprintf(stderr, "ERROR: Out of memory for line buffer\n");
            break;
        }

        /* Allocate page buffer */
        size_t page_size = (size_t)header.cupsBytesPerLine * header.cupsHeight;
        page_data = realloc(page_data, page_size);
        if (!page_data) {
            fprintf(stderr, "ERROR: Out of memory for page buffer\n");
            break;
        }

        /* Read the page */
        unsigned char *ptr = page_data;
        for (unsigned y = 0; y < header.cupsHeight; y++) {
            if (cupsRasterReadPixels(ras, line, header.cupsBytesPerLine) < header.cupsBytesPerLine) {
                fprintf(stderr, "ERROR: Short read on page %d, line %u\n", page, y);
                memset(line, 0, header.cupsBytesPerLine);
            }
            memcpy(ptr, line, header.cupsBytesPerLine);
            ptr += header.cupsBytesPerLine;
        }

        /* Encode page to JBIG */
        struct jbg_enc_state jbig_state;
        jbig_buffer_t jbig_buf;
        jbig_buffer_init(&jbig_buf);

        unsigned char *planes[1] = { page_data };

        jbg_enc_init(&jbig_state,
                     header.cupsWidth,
                     header.cupsHeight,
                     1,
                     &planes[0],
                     jbig_output_callback,
                     &jbig_buf);

        jbg_enc_options(&jbig_state,
                        JBG_ILEAVE | JBG_SMID,
                        JBG_LRLTWO | JBG_TPBON,
                        0, 0, 0);

        jbg_enc_out(&jbig_state);
        jbg_enc_free(&jbig_state);

        printf("@PJL SET PAGESTATUS=START\r\n");
        printf("@PJL SET COPIES=1\r\n");
        printf("@PJL SET MEDIASOURCE=%s\r\n", mediasource);
        printf("@PJL SET MEDIATYPE=PLAINRECYCLE\r\n");
        printf("@PJL SET PAPER=%s\r\n", pagesize);
        printf("@PJL SET PAPERWIDTH=%u\r\n", header.cupsWidth);
        printf("@PJL SET PAPERLENGTH=%u\r\n", header.cupsHeight);
        printf("@PJL SET RESOLUTION=%s\r\n", resolution);
        printf("@PJL SET IMAGELEN=%zu\r\n", jbig_buf.size);

        fwrite(jbig_buf.data, 1, jbig_buf.size, stdout);

        printf("@PJL SET DOTCOUNT=%u\r\n", header.cupsWidth * header.cupsHeight / 10);
        printf("@PJL SET PAGESTATUS=END\r\n");

        jbig_buffer_free(&jbig_buf);

        fprintf(stderr, "PAGE: %d 1\n", page);
    }

    printf("@PJL EOJ\r\n");
    printf("\x1b%%-12345X\n");

    free(line);
    free(page_data);
    cupsRasterClose(ras);

    if (page == 0) {
        fprintf(stderr, "ERROR: No pages in raster input\n");
        return 1;
    }

    fprintf(stderr, "INFO: Printed %d page(s)\n", page);
    return 0;
}
