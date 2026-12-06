#ifndef STYLE_GLASS_SOURCE_H
#define STYLE_GLASS_SOURCE_H
#include <windows.h>
#include "lib-win32-style/application/graphics/bitmap.h"

enum { STYLE_GLASS_BANDS=4, STYLE_GLASS_MAX_THUMBNAILS=64 };
typedef struct style_glass_tile {
    RECT screen, atlas;
} style_glass_tile;
typedef struct style_glass_window {
    HWND window;
    RECT bounds;
} style_glass_window;
typedef struct style_glass_source {
    HWND proxy;
    style_bitmap capture, blurred;
    style_glass_tile tiles[STYLE_GLASS_BANDS];
    style_glass_window windows[STYLE_GLASS_MAX_THUMBNAILS];
    unsigned count, thumbnail_count;
    ULONGLONG signature;
    HANDLE thumbnails[STYLE_GLASS_MAX_THUMBNAILS];
} style_glass_source;

/* Bands are physical screen rectangles in top, bottom, left, right order.
 * All operations are owned by the same GUI thread. */
BOOL style_glass_source_update(style_glass_source *, HWND target, const RECT bands[STYLE_GLASS_BANDS], BOOL *changed);
BOOL style_glass_source_paint(const style_glass_source *, HDC, RECT, unsigned, COLORREF, BYTE);
void style_glass_source_close(style_glass_source *);
#endif
