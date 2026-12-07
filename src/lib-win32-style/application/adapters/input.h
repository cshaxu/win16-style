#ifndef STYLE_OVERLAY_INPUT_H
#define STYLE_OVERLAY_INPUT_H
#include "frame.h"
/* Caller pins the attached frame across native and provider reentry. */
BOOL style_overlay_input_message(style_overlay_frame *,UINT,WPARAM,LPARAM,LRESULT *);
#endif
