#ifndef STYLE_OVERLAY_HOST_H
#define STYLE_OVERLAY_HOST_H
#include <windows.h>
#include <commctrl.h>
#include "../lifecycle/instance.h"

/* Initialize instance with one retained call and a dispose operation; every synchronous entry that
 * can reenter or detach must retain until it returns. Detach requires a held
 * reference and a successfully installed owner subclass. It leaves the host
 * attached on owner-subclass removal failure; repeated detach is harmless. */
typedef struct style_overlay_host {
    style_instance instance;
    HWND owner,surface;
    BOOL (*surface_message)(void *,HWND,UINT,WPARAM,LPARAM,LRESULT *);
    BOOL (*owner_message)(void *,HWND,UINT,WPARAM,LPARAM,LRESULT *);
    void (*owner_activation)(void *,UINT,WPARAM);
    void (*before_surface_remove)(void *);
    void (*after_surface_remove)(void *);
    BOOL (*refresh)(void *);
} style_overlay_host;

BOOL style_overlay_host_detach(style_overlay_host *host);
LRESULT CALLBACK style_overlay_host_owner_proc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
LRESULT CALLBACK style_overlay_host_surface_proc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
/* Caller holds one reference. Installs owner and surface; failure to
 * install the owner marks detached without calling detach callbacks. Later
 * failures detach installed windows. refresh may synchronously detach. */
BOOL style_overlay_host_start(style_overlay_host *host,BOOL (*refresh)(void *));
#endif
