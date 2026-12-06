#include "observed_frame_style.h"
#include "native_caption_style.h"
#include "native_scroll_style.h"
#include "v3_frame.h"
#include "v4_atlas.h"

DWORD classic_observed_frame_load(HMODULE module,const style_resize_theme_ops *resize,
    style_observed_frame_theme *frame,style_native_scroll *scroll)
{
    classic_theme_mapping source={0};
    DWORD error=classic_theme_attachment_layout(module,CLASSIC_WINDOW_PROVIDER_NONCLIENT,&source);
    if(error || !source.resources)return error;
    const classic_theme *theme=&source.model;
    *frame=(style_observed_frame_theme){
        .present=TRUE,.title_buttons=theme->title_buttons,.caption_metrics=theme->caption_metrics,
        .caption_presentation=theme->caption_presentation,.border_presentation=theme->border_presentation,
        .colors=theme->frame,.active=classic_theme_caption_palette(TRUE,theme),.inactive=classic_theme_caption_palette(FALSE,theme),
        .caption_font=theme->caption_font,.small_caption_font=theme->small_caption_font,
        .menu_font=theme->menu_font,.menu_bar=theme->menu_bar,.menu_text_flags=theme->menu_metrics.text_flags
    };
    classic_theme_native_menu(&frame->menu,&source);
    (void)classic_caption_art_read(source.resources,&theme->caption_images,&frame->art);
    classic_theme_native_scroll(scroll,theme);
    if(source.v3.resources){
        if(!msstyles_v3_frame_images(&source.v3,&frame->sprites)){classic_theme_close(&source);return ERROR_INVALID_DATA;}
        frame->sprite_resources=source.resources;
        frame->resize_theme=resize;
        source.resources=NULL;
    }else if(source.v4.module){
        HRESULT status=msstyles_v4_frame_sprites(&source.v4,&frame->sprites);
        if(FAILED(status)){classic_theme_close(&source);return HRESULT_CODE(status);}
        frame->glass_enabled=source.glass.has_colorization && !source.glass.opaque && !source.glass.composition_disabled;
        frame->glass_maximized=source.glass.transparency_enabled;
        frame->glass_color=source.glass.colorization;
        frame->dispose_sprites=msstyles_v4_frame_dispose;
        frame->sprite_resources=source.resources;
        if(frame->sprites.corner_diameter)frame->resize_theme=resize;
        source.resources=NULL;
    }
    classic_theme_close(&source);
    return ERROR_SUCCESS;
}
