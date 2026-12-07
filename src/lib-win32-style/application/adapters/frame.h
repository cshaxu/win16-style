#ifndef STYLE_OVERLAY_FRAME_H
#define STYLE_OVERLAY_FRAME_H
#include "host.h"
#include "../graphics/bitmap.h"
#include "../menu/owner.h"

typedef struct style_overlay_frame_ops {
    BOOL (*geometry)(void *,RECT *outer,RECT *hole,POINT *menu_anchor);
    void (*paint)(void *,HDC);
    LRESULT (*hit)(void *,POINT);
    BOOL (*can_maximize)(void *);
    BOOL (*menu_message)(void *,HWND,UINT,WPARAM,LPARAM,BOOL owner,LRESULT *);
    void (*dispose)(void *);
} style_overlay_frame_ops;

/* One GUI-thread-owned object, embedded in a renderer allocation. The host
 * pins it through synchronous callbacks, menu tracking and detach. The root
 * owns common state/resources; the renderer owns layout/fonts and releases
 * the enclosing allocation in dispose, after common resources are released. */
typedef struct style_overlay_frame {
    style_overlay_host host;
    style_bitmap bitmap;
    style_menu_owner menu;
    BOOL updating,active,hot,tracking,no_menu;
    int pressed;
    HWND menu_window;
    POINT menu_anchor;
    const style_overlay_frame_ops *ops;
    void *context;
} style_overlay_frame;

BOOL style_overlay_frame_validate(HWND);
BOOL style_overlay_frame_start(style_overlay_frame *,HWND,const style_overlay_frame_ops *,void *);
BOOL style_overlay_frame_remove(HWND);
HWND style_overlay_frame_surface(HWND);
/* Menu renderer selection notification; context is the complete frame. */
void style_overlay_frame_menu_selection(HWND,void *,BOOL);
#endif
