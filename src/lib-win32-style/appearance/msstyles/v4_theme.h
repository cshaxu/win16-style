#ifndef STYLE_MSSTYLES_V4_THEME_H
#define STYLE_MSSTYLES_V4_THEME_H

#include "v4_property.h"
#include <windows.h>

typedef struct msstyles_v4_bytes {
    const BYTE *data;
    size_t size;
} msstyles_v4_bytes;

/* This view borrows the data-only module for its entire lifetime. */
typedef struct msstyles_v4_theme {
    HMODULE module;
    msstyles_v4_bytes classes, bases, properties;
    size_t class_count, globals;
} msstyles_v4_theme;

HRESULT msstyles_v4_theme_read(HMODULE,PCWSTR size,PCWSTR color,msstyles_v4_theme *);
HRESULT msstyles_v4_theme_class(const msstyles_v4_theme *,PCWSTR name,size_t *);
HRESULT msstyles_v4_theme_property(const msstyles_v4_theme *,size_t cls,
    uint32_t part,uint32_t state,uint32_t name,msstyles_v4_property *);
HRESULT msstyles_v4_theme_png(const msstyles_v4_theme *,PCWSTR type,uint32_t id,
    msstyles_v4_bytes *,SIZE *);

#endif
