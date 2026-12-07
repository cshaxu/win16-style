#ifndef STYLE_OVERLAY_SURFACE_H
#define STYLE_OVERLAY_SURFACE_H
#include <windows.h>
#include "lib-win32-style/application/graphics/bitmap.h"
/* Coordinates are relative to the returned outer rectangle. Title may be NULL.
 * Handles are borrowed; the caller revalidates before using the result. */
BOOL style_overlay_frame_bounds(HWND window,RECT *outer,RECT *content,BOOL *zoomed);
/* Preserve native invisible sizing margins without consuming client pixels. */
LRESULT style_overlay_resize_margin_hit(LRESULT hit,POINT point,const RECT *outer,
    const RECT *client,SIZE corner,BOOL sizeable);
/* The bitmap is already painted; hole is a valid rectangle within its bounds.
 * The caller keeps the detached flag and all HWNDs alive until return. */
BOOL style_overlay_surface_present(HWND owner,HWND surface,const RECT *outer,
    const RECT *hole,style_bitmap *bitmap,const BOOL *detached);

/* Caller pins the frame across geometry/paint and native reentry. */
struct style_overlay_frame;
BOOL style_overlay_surface_refresh(struct style_overlay_frame *);
#endif
