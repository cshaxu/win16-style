#ifndef STYLE_MSSTYLES_OBSERVED_FRAME_STYLE_H
#define STYLE_MSSTYLES_OBSERVED_FRAME_STYLE_H
#include "lib-win32-style/application/window/observed_frame.h"

/* The frame takes ownership of retained bitmap resources and sprite disposal. */
DWORD classic_observed_frame_load(HMODULE,const style_resize_theme_ops *,style_observed_frame_theme *,
    style_native_scroll *);
#endif
