#include "date_runtime.h"
#include "../control_class.h"
#include "../../window/window_identity.h"

void style_observed_date_setup(HWND window,const style_instance *instance,style_observed_date_runtime *date)
{
    date->button=(style_control_native_combo_state){.candidate=TRUE,.parent=GetParent(window),
        .owner=(HMODULE)GetClassLongPtrW(window,GCLP_HMODULE),.native_legacy_date=TRUE};
    style_control_native_combo_settle(window,WM_PAINT,instance,&date->button,TRUE);
}

void style_observed_date_close(style_observed_date_runtime *date,const style_instance *instance,
    style_native_theme_fn native_theme)
{
    HWND popup=date->popup;
    date->popup=NULL;
    if(popup && style_theme_owned(popup,instance->context))
        style_theme_remove(popup,instance->context,native_theme);
}

void style_observed_date_notify(style_observed_date_runtime *date,const style_instance *instance,
    style_native_theme_fn native_theme,HWND parent,const NMHDR *notice)
{
    HWND picker=instance->window;
    if(notice->hwndFrom!=picker || instance->detached || GetParent(picker)!=parent)return;
    if(notice->code==DTN_CLOSEUP)style_observed_date_close(date,instance,native_theme);
    if(notice->code!=DTN_DROPDOWN)return;
    HWND popup=(HWND)SendMessageW(picker,DTM_GETMONTHCAL,0,0);
    WCHAR name[64];
    if(instance->detached || !win32_style_window_current_thread(popup) ||
        !GetClassNameW(popup,name,ARRAYSIZE(name)) || !style_control_class_is_named(popup,MONTHCAL_CLASSW,name) ||
        style_theme_retained(popup) || !style_theme_capture(popup))return;
    date->popup=popup;
    if(!style_theme_suppress(popup,instance->context,native_theme)){
        date->popup=NULL;
        (void)style_theme_terminal(popup,instance->context);
    }
}
