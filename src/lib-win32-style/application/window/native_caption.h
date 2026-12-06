#ifndef STYLE_NATIVE_CAPTION_H
#define STYLE_NATIVE_CAPTION_H
#include <windows.h>
#include "lib-win32-style/application/window/caption_slots.h"
#include "caption_paint.h"
#include "frame_border.h"

#include "palette.h"

typedef struct style_native_caption_colors {
    COLORREF left, right, text;
    BOOL gradient;
} style_native_caption_colors;

style_native_caption_colors style_native_caption_palette(BOOL active);
enum style_native_caption_part { STYLE_NATIVE_CAPTION_MINIMIZE, STYLE_NATIVE_CAPTION_MAXIMIZE, STYLE_NATIVE_CAPTION_HELP, STYLE_NATIVE_CAPTION_CLOSE, STYLE_NATIVE_CAPTION_BUTTONS };
typedef struct style_native_caption_layout {
    RECT band, icon, buttons[STYLE_NATIVE_CAPTION_BUTTONS],system;
    UINT system_flags,left_buttons;
    BOOL system_on_right;
    const style_frame_sprites *sprites;
    BOOL active, backdrop;
    RECT sprite_band;
} style_native_caption_layout;

int style_native_caption_height(UINT dpi,BOOL tool);
int style_native_caption_measure_height(UINT dpi,BOOL tool,const classic_caption_metrics *,int floor);
void style_native_frame_border_paint(HDC,RECT,int,const style_border_presentation *,const style_frame_colors *,COLORREF,BOOL dialog);
BOOL style_native_caption_buttons_with_system(const RECT *title,UINT dpi,BOOL tool,
    const BOOL present[4],const classic_button_group *group,const classic_caption_metrics *metrics,
    RECT bounds[4],RECT *system);
BOOL style_native_caption_sprite_buttons(const style_frame_sprites *sprites,RECT outer,
    const RECT *caption,const BOOL present[STYLE_NATIVE_CAPTION_BUTTONS],UINT dpi,
    BOOL sizeable,BOOL maximized,RECT bounds[STYLE_NATIVE_CAPTION_BUTTONS]);
unsigned style_native_caption_left_buttons(const classic_button_group *group);
BOOL style_native_caption_system_side(const classic_button_group *group,BOOL *on_right);
void style_native_caption_render(HDC dc,const style_native_caption_layout *layout,PCWSTR title,HICON icon,
    HFONT font,UINT dpi,style_native_caption_colors colors,const style_frame_colors *frame,
    const style_caption_presentation *presentation,BOOL maximized,
    const UINT button_flags[STYLE_NATIVE_CAPTION_BUTTONS],const classic_caption_art *art);
style_frame_colors style_native_frame_colors(const style_frame_colors *defined);
#endif
