#ifndef STYLE_MSSTYLES_V4_ATLAS_H
#define STYLE_MSSTYLES_V4_ATLAS_H

#include "v4_theme.h"
#include "lib-win32-style/application/graphics/dib_strip.h"
#include <wincodec.h>

typedef struct msstyles_v4_atlas {
    const msstyles_v4_theme *theme;
    IWICFormatConverter *pixels;
    size_t cls;
    SIZE dimensions;
} msstyles_v4_atlas;

/* Caller initializes COM and keeps the theme mapping alive until atlas close. */
HRESULT msstyles_v4_atlas_open(const msstyles_v4_theme *,IWICImagingFactory *,PCWSTR cls,
    msstyles_v4_atlas *);
void msstyles_v4_atlas_close(msstyles_v4_atlas *);
/* Returns a vertical strip with straight-alpha BGRA. The caller frees its bits. */
HRESULT msstyles_v4_atlas_strip(const msstyles_v4_atlas *,uint32_t part,style_dib_strip *);

struct classic_theme;
struct style_frame_sprites;
HRESULT msstyles_v4_frame_model(const msstyles_v4_theme *,struct classic_theme *);
HRESULT msstyles_v4_frame_sprites(const msstyles_v4_theme *,struct style_frame_sprites *);
void msstyles_v4_frame_dispose(struct style_frame_sprites *);

#endif
