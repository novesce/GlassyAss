// SPDX-License-Identifier: GPL-3.0-only
// Offline converter. Only the already rasterized WebP images go into the APK.
#include <librsvg/rsvg.h>
#include <webp/encode.h>
#include <stdint.h>
#include <stdio.h>

enum { EDGE = 192 };
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    GError *err = nullptr;
    RsvgHandle *icon = rsvg_handle_new_from_file(argv[1], &err);
    if (!icon) goto bad;
    cairo_surface_t *image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, EDGE, EDGE);
    cairo_t *cr = cairo_create(image);
    const RsvgRectangle view = {0, 0, EDGE, EDGE};
    if (!rsvg_handle_render_document(icon, cr, &view, &err)) goto bad;
    cairo_destroy(cr);
    g_object_unref(icon);
    cairo_surface_flush(image);
    unsigned char rgba[EDGE * EDGE * 4];
    const unsigned char *pixels = cairo_image_surface_get_data(image);
    int stride = cairo_image_surface_get_stride(image);
    int visible = 0;
    for (int y = 0; y < EDGE; ++y) {
        const uint32_t *row = (const uint32_t *)(pixels + stride * y);
        for (int x = 0; x < EDGE; ++x) {
            uint32_t color = row[x], a = color >> 24;
            visible |= a;
            unsigned char *out = rgba + (y * EDGE + x) * 4;
            for (int i = 0; i < 3; ++i) {
                unsigned c = (color >> (16 - 8*i)) & 255;
                out[i] = a ? (c * 255 + a/2) / a : 0;
            }
            out[3] = a;
        }
    }
    cairo_surface_destroy(image);
    if (!visible) goto bad;
    uint8_t *data = nullptr;
    size_t n = WebPEncodeRGBA(rgba, EDGE, EDGE, EDGE * 4, 92, &data);
    FILE *f = n ? fopen(argv[2], "wb") : nullptr;
    if (!f || fwrite(data, 1, n, f) != n || fclose(f)) goto bad;
    WebPFree(data);
    return 0;
bad:
    fprintf(stderr, "%s: %s\n", argv[1], err ? err->message : "empty image or encode error");
    return 1;
}
