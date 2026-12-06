#ifndef WIN16_DEMO_DIALOGS_H
#define WIN16_DEMO_DIALOGS_H
#include <windows.h>

typedef struct demo_dialog_item {
    const WCHAR *text;
    int x,y,width,id;
    BOOL heading;
} demo_dialog_item;

/* The catalog borrows these constant layout entries in creation order. */
const demo_dialog_item *demo_dialog_layout(size_t *);
BOOL demo_dialog_execute(HWND,unsigned);
void demo_dialog_failure(HWND,PCWSTR);
BOOL demo_dialog_notify(HWND,UINT,LPARAM);
BOOL demo_dialog_message(MSG *);
void demo_dialog_close(HWND);
#endif
