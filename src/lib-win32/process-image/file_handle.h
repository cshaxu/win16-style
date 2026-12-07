#ifndef WIN32_PROCESS_IMAGE_FILE_HANDLE_H
#define WIN32_PROCESS_IMAGE_FILE_HANDLE_H
#include <windows.h>
/* Caller supplies a synchronous file positioned at offset zero. Validates a
 * non-reparse DLL for the caller architecture; advances the borrowed file pointer. */
DWORD win32_process_image_validate_dll_handle(HANDLE file);
/* Compare synchronous file handles positioned at the beginning. The caller
 * retains file identity, sharing and lifetime policy. Advances both offsets. */
BOOL win32_process_image_equal_file_contents(HANDLE left,HANDLE right,BOOL allow_empty);
#endif
