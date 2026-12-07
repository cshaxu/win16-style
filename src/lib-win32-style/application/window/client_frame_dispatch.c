#include "lib-win32-style/application/window/frame.h"
#include "client_frame_dispatch.h"
#include "lib-win32-style/application/menu/menu_input.h"
#include "lib-win32-style/application/menu/owned_rows.h"
#include "lib-win32-style/application/menu/tracking.h"
#include <commctrl.h>
#include <windowsx.h>
typedef struct menu_selection { style_client_frame *state;style_client_frame_menu_button_painter paint; } menu_selection;
static void menu_button(HWND window,void *context,BOOL selected)
{menu_selection *s=context;(void)selected;s->paint(window,s->state,HTSYSMENU);}
LRESULT style_client_frame_dispatch(HWND w,style_client_frame *s,UINT msg,WPARAM wp,LPARAM lp,
    const style_client_frame_dispatch_services *v)
{

    LRESULT result=0;style_full_client_layout l;POINT point;RECT r;
    style_instance_retain(&s->instance);
    if(s->menu_only && msg!=WM_ENTERMENULOOP && msg!=WM_EXITMENULOOP && msg!=WM_INITMENUPOPUP && msg!=WM_MENUCHAR && msg!=WM_MEASUREITEM && msg!=WM_DRAWITEM && msg!=WM_NCDESTROY)goto forward;
    /* Maximized MDI children merge their controls into the frame menu.
     * Preserve DefMDIChildProc's native geometry/dispatch for that state;
     * merged-control retro painting is a separate S4 menu surface. */
    if((GetWindowLongPtr(w,GWL_EXSTYLE)&WS_EX_MDICHILD) && IsZoomed(w) &&
       msg!=WM_NCDESTROY)goto forward;
    /* Hidden creation retains the application's geometry until showing. */
    if(s->native.pending && msg==WM_NCACTIVATE)s->native.active=(BOOL)wp;
    if(s->native.pending && msg==WM_DPICHANGED){
        result=DefSubclassProc(w,msg,wp,lp);
        if(!s->instance.detached)v->message->refresh_font(w,s);
        goto done;
    }
    if(s->native.pending && msg!=WM_SHOWWINDOW && msg!=WM_NCDESTROY)goto forward;
    if(style_frame_resize_message(w,&s->native,msg,wp,lp,&result))goto done;
    if(s->instance.detached)goto done;
    /* Our menu bar is custom nonclient chrome. USER hot-tracks HTMENU before
     * NC mouse dispatch (classic/WOW has no UAH draw callback to intercept).
     * Expose neutral nonclient hit-test ownership and route clicks by our
     * measured menu rectangle; never alter the application's HMENU. */
    if((msg==WM_NCLBUTTONDOWN || msg==WM_NCLBUTTONDBLCLK) && wp==HTBORDER && v->input->layout(w,s,&l)){
        GetWindowRect(w,&r);point.x=GET_X_LPARAM(lp)-r.left;point.y=GET_Y_LPARAM(lp)-r.top;
        wp=style_menu_route_click(msg,wp,PtInRect(&l.menu,point));
    }
    switch(msg){
    case WM_SETICON: {
        if(!v->input->layout(w,s,&l) || IsRectEmpty(&l.icon))goto forward;
        result=DefSubclassProc(w,msg,wp,lp);
        if(!s->instance.detached)v->message->paint(w,v->message->context,NULL);
        break;
    }
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        if(!s->dialog)goto forward;
        result=style_window_dialog_colors((HDC)wp,&s->palette);break;
    case WM_SHOWWINDOW:
    case WM_NCCALCSIZE:
    case WM_NCPAINT:
    case WM_SETCURSOR:
    case STYLE_NCUAHDRAWCAPTION:
    case STYLE_NCUAHDRAWFRAME:
    case STYLE_UAHDRAWMENU:
    case STYLE_UAHDRAWMENUITEM:
    case WM_NCACTIVATE:
    case WM_NCHITTEST:
    case WM_PRINT:
    case WM_SETTEXT:
    case WM_HSCROLL:
    case WM_VSCROLL:
    case WM_DPICHANGED:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED: {
        if(style_frame_message(&s->instance,&s->native,msg,wp,lp,v->message,&result))break;
        goto forward;
    }
    case WM_MEASUREITEM:
    case WM_DRAWITEM:
    case WM_MENUCHAR:
    case WM_INITMENUPOPUP:
    case WM_EXITMENULOOP:
    case WM_ENTERMENULOOP: {
        menu_selection selection={s,v->paint_button};
        style_menu_client_theme theme={&s->palette,s->fonts.menu,s->fonts.dpi,&selection,menu_button,
            &s->menu_popup,&s->menu_metrics,&s->menu_art,&s->menu};
        if(style_menu_owner_message(&s->menu,w,msg,wp,lp,&style_menu_client_operations,&theme,&result))break;
        goto forward;
    }
    case WM_KEYDOWN:
    case WM_KILLFOCUS:
    case WM_NCMOUSEMOVE:
    case WM_NCMOUSEHOVER:
    case WM_NCMOUSELEAVE:
    case WM_NCLBUTTONDBLCLK:
    case WM_NCLBUTTONDOWN:
    case WM_LBUTTONDOWN:
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED: {
        if(style_client_frame_input(w,s,msg,wp,lp,v->input,&result))break;
        goto forward;
    }
    case WM_SYSCOMMAND:
        if(style_client_frame_input(w,s,msg,wp,lp,v->input,&result))break;
        goto forward;
    case WM_MENUSELECT:
        style_menu_tracking_update(w,msg,wp,lp);
        goto forward;
    case WM_NCDESTROY:
        (void)v->terminal(w);
        result=DefSubclassProc(w,msg,wp,lp);break;
    default:
forward:
        result=DefSubclassProc(w,msg,wp,lp);break;
    }
done:
    style_instance_release(&s->instance);
    return result;

}
