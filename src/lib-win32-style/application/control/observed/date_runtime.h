#ifndef STYLE_OBSERVED_DATE_RUNTIME_H
#define STYLE_OBSERVED_DATE_RUNTIME_H
#include "../calendar_colors.h"
#include "../control_native_combo.h"
#include "../../lifecycle/theme_state.h"

/* Window-thread native state. The containing instance pins it across messages. */
typedef struct style_observed_date_runtime {
    style_control_native_combo_state button;
    style_calendar_colors colors;
    HWND popup;
} style_observed_date_runtime;

void style_observed_date_setup(HWND,const style_instance *,style_observed_date_runtime *);
void style_observed_date_close(style_observed_date_runtime *,const style_instance *,style_native_theme_fn);
void style_observed_date_notify(style_observed_date_runtime *,const style_instance *,style_native_theme_fn,HWND,const NMHDR *);
#endif
