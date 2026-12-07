#ifndef STYLE_MSSTYLES_OVERLAY_FRAME_STYLE_H
#define STYLE_MSSTYLES_OVERLAY_FRAME_STYLE_H
#include "native_caption_style.h"
#include "frame_font.h"
#include "lib-win32-style/application/adapters/win32/overlay_frame.h"
static inline BOOL classic_overlay_client_frame(HWND owner,
    const classic_theme_mapping *source)
{
    style_overlay_client_theme theme={.refresh_fonts=style_frame_fonts_refresh};
    style_window_palette_default(&theme.palette);
    if(source){
        const classic_theme *m=&source->model;
        theme.title_buttons=m->title_buttons;theme.caption_metrics=m->caption_metrics;
        theme.caption_presentation=m->caption_presentation;theme.border_presentation=m->border_presentation;
        theme.caption_font=m->caption_font;theme.menu_font=m->menu_font;
        theme.menu_bar=m->menu_bar;theme.menu_popup=m->menu_popup;theme.menu_metrics=m->menu_metrics;
        theme.active_end=m->active.end;theme.inactive_end=m->inactive.end;theme.gradient=m->gradient;
        classic_theme_window_palette(&theme.palette,m);
        (void)style_menu_art_read(source->resources,m->menu_images,&theme.menu_art);
        (void)classic_caption_art_read(source->resources,&m->caption_images,&theme.art);
    }
    return style_overlay_client_frame_apply(owner,&theme);
}

static inline BOOL classic_overlay_client_current(HMODULE module,HWND owner)
{
    classic_theme_mapping source={0};
    DWORD error=classic_theme_attachment_layout(module,CLASSIC_WINDOW_PROVIDER_FULL_CLIENT,&source);
    if(error){SetLastError(error);return FALSE;}
    BOOL result=classic_overlay_client_frame(owner,source.resources?&source:NULL);
    error=GetLastError();
    classic_theme_close(&source);
    SetLastError(error);
    return result;
}

#endif
