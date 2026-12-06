#include "lib-win32-style/application/control/scroll_extent.h"
#include "classic_theme_reader.h"
#include <wchar.h>

static volatile LONG process_profile=-1;
static _Thread_local unsigned thread_profile;
static BOOL (*read_global_profile)(unsigned *);

static PWSTR sibling_path(HMODULE renderer,PWSTR path,DWORD capacity)
{
    DWORD length=GetModuleFileNameW(renderer,path,capacity);
    if(!length)return NULL;
    if(length>=capacity){SetLastError(ERROR_FILENAME_EXCED_RANGE);return NULL;}
    WCHAR *tail=wcsrchr(path,L'\\');
    if(!tail){SetLastError(ERROR_INVALID_NAME);return NULL;}
    return tail+1;
}

static BOOL folder_name(PCWSTR name)
{
    size_t n=name?wcsnlen_s(name,MAX_PATH):0;
    return n && n<MAX_PATH && wcsncmp(name,L"--",2) && name[n-1]!=L'.' && name[n-1]!=L' ' &&
        !wcspbrk(name,L"\\/:*?\"<>|");
}

static BOOL hash_folder(PCWSTR folder,unsigned *hash)
{
    WCHAR folded[3*MAX_PATH];
    if(!LCMapStringW(LOCALE_INVARIANT,LCMAP_UPPERCASE,folder,-1,folded,ARRAYSIZE(folded)))
        return FALSE;
    unsigned value=2166136261u;
    for(PCWSTR p=folded;*p;++p)value=(value^(unsigned)*p)*16777619u;
    *hash=value;return TRUE;
}

#ifndef STYLE_THEME_EXTERNAL_ONLY
static unsigned legacy_profile(PCWSTR folder,classic_theme_family family)
{
    unsigned hash;
    if(!hash_folder(folder,&hash))return CLASSIC_THEME_PROFILE_CAP;
    return ((hash&0x07fffffcu)|4u)*2u+(unsigned)family;
}
#endif

/* Legacy custom profiles leave bits 1 and 2 clear. Keep identifiers in
 * the same bounded message space while those profiles are still accepted. */
unsigned classic_theme_folder_id(PCWSTR folder)
{
    unsigned hash;
    if(!folder_name(folder) || !hash_folder(folder,&hash))return CLASSIC_THEME_PROFILE_CAP;
    return (hash&(CLASSIC_THEME_PROFILE_CAP-1u))|8u|CLASSIC_THEME_FOLDER_ID_MARKER;
}

/* Default folder IDs set bit 3. Explicit color IDs leave it clear,
 * while sharing the existing folder-profile namespace and DWORD transport. */
unsigned classic_theme_color_id(PCWSTR folder,PCWSTR color)
{
    unsigned folder_hash,color_hash;
    if(!folder_name(folder) || !color || !*color ||
       !hash_folder(folder,&folder_hash) || !hash_folder(color,&color_hash))
        return CLASSIC_THEME_PROFILE_CAP;
    unsigned combined=(folder_hash^color_hash)*16777619u;
    return (combined&(CLASSIC_THEME_PROFILE_CAP-1u)&~8u)|16u|CLASSIC_THEME_FOLDER_ID_MARKER;
}

static BOOL color_profile(unsigned id)
{return classic_theme_is_folder_id(id) && !(id&8u);}

void classic_theme_set_process_profile(unsigned profile,classic_theme_family family)
{InterlockedExchange(&process_profile,(LONG)classic_theme_encode_selection((classic_theme_selection){profile,family}));}

void classic_theme_set_global_profile_reader(BOOL (*read)(unsigned *))
{read_global_profile=read;}

unsigned classic_theme_process_profile(void)
{
    LONG encoded=InterlockedCompareExchange(&process_profile,0,0);
    return encoded<0?0:(unsigned)encoded&(CLASSIC_THEME_PROFILE_CAP-1u);
}

unsigned classic_theme_enter_profile(classic_theme_selection selection)
{
    unsigned previous=thread_profile;
    thread_profile=classic_theme_encode_selection(selection)+1u;
    return previous;
}

void classic_theme_leave_profile(unsigned previous)
{thread_profile=previous;}

HRESULT classic_theme_open_folder_color(HMODULE renderer,PCWSTR folder,PCWSTR color,classic_theme_mapping *source,
    classic_theme_family *family)
{
    if(!renderer || !folder_name(folder) || !source || source->resources || !family)
        return E_INVALIDARG;
    WCHAR path[32768];PWSTR filename=sibling_path(renderer,path,ARRAYSIZE(path));
    if(!filename)return HRESULT_FROM_WIN32(GetLastError());
    size_t capacity=ARRAYSIZE(path)-(size_t)(filename-path);
    if(wcscpy_s(filename,capacity,folder))return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    DWORD attributes=GetFileAttributesW(path);
    if(attributes==INVALID_FILE_ATTRIBUTES)return HRESULT_FROM_WIN32(GetLastError());
    if(!(attributes&FILE_ATTRIBUTE_DIRECTORY) || (attributes&FILE_ATTRIBUTE_REPARSE_POINT))
        return HRESULT_FROM_WIN32(ERROR_DIRECTORY);
    if(wcscat_s(filename,capacity,L"\\*.theme"))return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);

    WIN32_FIND_DATAW entry;WCHAR descriptor[MAX_PATH]={0};
    HANDLE search=FindFirstFileW(path,&entry);
    if(search==INVALID_HANDLE_VALUE)return HRESULT_FROM_WIN32(GetLastError());
    do{
        PCWSTR ext=wcsrchr(entry.cFileName,L'.');
        if(!ext || _wcsicmp(ext,L".theme") ||
           (entry.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))continue;
        if(descriptor[0]){FindClose(search);return HRESULT_FROM_WIN32(ERROR_DUP_NAME);}
        wcscpy(descriptor,entry.cFileName);
    }while(FindNextFileW(search,&entry));
    DWORD error=GetLastError();FindClose(search);
    if(error!=ERROR_NO_MORE_FILES)return HRESULT_FROM_WIN32(error);
    if(!descriptor[0])return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if(swprintf_s(filename,capacity,L"%ls\\%ls",folder,descriptor)<0)
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    classic_theme_mapping candidate={0};
    HRESULT result=classic_theme_open_descriptor_color(path,color,&candidate);
    if(FAILED(result))return result;
    if(color && !candidate.v3.resources){
        classic_theme_close(&candidate);
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    unsigned provider=candidate.model.dialog_policy.window_provider;
    if(!provider){
        classic_theme_close(&candidate);
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    /* The window-thread routes currently require the full-client adapter.
     * A compatible adapter does not grant any undeclared route. */
    if(candidate.hosts.enabled && provider!=CLASSIC_WINDOW_PROVIDER_FULL_CLIENT){
        classic_theme_close(&candidate);
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    classic_theme_family selected=(classic_theme_family)(provider-1u);
    candidate.family=selected;
    *family=selected;*source=candidate;return S_OK;
}

HRESULT classic_theme_open_folder(HMODULE renderer,PCWSTR folder,classic_theme_mapping *source,
    classic_theme_family *family)
{return classic_theme_open_folder_color(renderer,folder,NULL,source,family);}

void classic_theme_visit_folders(HMODULE renderer,classic_theme_visit visit,void *context)
{
    if(!renderer || !visit)return;
    WCHAR path[32768];PWSTR filename=sibling_path(renderer,path,ARRAYSIZE(path));
    if(!filename ||
       wcscpy_s(filename,ARRAYSIZE(path)-(size_t)(filename-path),L"*"))return;
    WIN32_FIND_DATAW entry;
    HANDLE search=FindFirstFileW(path,&entry);
    if(search==INVALID_HANDLE_VALUE)return;
    do{
        if(!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ||
           (entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) || !folder_name(entry.cFileName))continue;
        classic_theme_mapping candidate={0};classic_theme_family family;
        if(FAILED(classic_theme_open_folder(renderer,entry.cFileName,&candidate,&family)))continue;
        BOOL more=visit(entry.cFileName,&candidate,context);
        classic_theme_close(&candidate);
        if(!more)break;
    }while(FindNextFileW(search,&entry));
    FindClose(search);
}

static HRESULT match_color(HMODULE renderer,PCWSTR folder,unsigned profile,
    WCHAR *color,size_t capacity)
{
    classic_theme_mapping source={0};
    classic_theme_family family;
    if(FAILED(classic_theme_open_folder(renderer,folder,&source,&family)))return S_FALSE;
    HRESULT result=S_FALSE;
    if(source.v3.resources){
        PCWSTR token;
        msstyles_v3_text label;
        for(size_t i=0;msstyles_v3_color_at(&source.v3,i,&token,&label)==S_OK;++i){
            if(classic_theme_color_id(folder,token)!=profile)continue;
            if(result==S_OK){result=HRESULT_FROM_WIN32(ERROR_DUP_NAME);break;}
            wcscpy_s(color,capacity,token);
            result=S_OK;
        }
    }
    classic_theme_close(&source);
    return result;
}

static HRESULT profile_folder(HMODULE renderer,unsigned profile,WCHAR folder[MAX_PATH],
    WCHAR color[MSSTYLES_THEME_TOKEN_CAPACITY])
{
#ifdef STYLE_THEME_EXTERNAL_ONLY
    if(!classic_theme_is_folder_id(profile))return E_INVALIDARG;
#else
    if(profile>=CLASSIC_THEME_PROFILE_CAP || (profile>1 && profile<CLASSIC_THEME_PROFILE_FIRST_CUSTOM))
        return E_INVALIDARG;
#endif
    WCHAR path[32768];PWSTR filename=sibling_path(renderer,path,ARRAYSIZE(path));
    if(!filename)return HRESULT_FROM_WIN32(GetLastError());
    if(wcscpy_s(filename,ARRAYSIZE(path)-(size_t)(filename-path),L"*"))
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    WIN32_FIND_DATAW entry;folder[0]=0;color[0]=0;
    HANDLE search=FindFirstFileW(path,&entry);
    if(search==INVALID_HANDLE_VALUE)return HRESULT_FROM_WIN32(GetLastError());
#ifndef STYLE_THEME_EXTERNAL_ONLY
    BOOL opaque=classic_theme_is_folder_id(profile);
#endif
    do{
        if(!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ||
           (entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) || !folder_name(entry.cFileName))continue;
        if(color_profile(profile)){
            WCHAR token[MSSTYLES_THEME_TOKEN_CAPACITY];
            HRESULT match=match_color(renderer,entry.cFileName,profile,token,ARRAYSIZE(token));
            if(FAILED(match)){FindClose(search);return match;}
            if(match==S_FALSE)continue;
            wcscpy(color,token);
        }else
#ifndef STYLE_THEME_EXTERNAL_ONLY
        if(profile<2){
            classic_theme_mapping source={0};classic_theme_family family;
            if(FAILED(classic_theme_open_folder(renderer,entry.cFileName,&source,&family)))continue;
            BOOL compatible=(unsigned)family==profile && !_wcsicmp(source.compatibility_folder,entry.cFileName);
            classic_theme_close(&source);
            if(!compatible)continue;
        }else
#endif
        {
            unsigned id=classic_theme_folder_id(entry.cFileName);
#ifndef STYLE_THEME_EXTERNAL_ONLY
            if(!opaque)id=legacy_profile(entry.cFileName,classic_theme_profile_family(profile));
#endif
            if(id!=profile)continue;
        }
        if(folder[0]){FindClose(search);return HRESULT_FROM_WIN32(ERROR_DUP_NAME);}
        wcscpy(folder,entry.cFileName);
    }while(FindNextFileW(search,&entry));
    DWORD error=GetLastError();FindClose(search);
    if(error!=ERROR_NO_MORE_FILES)return HRESULT_FROM_WIN32(error);
    return folder[0]?S_OK:HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
}

HRESULT classic_theme_profile_folder(HMODULE renderer,unsigned profile,WCHAR folder[MAX_PATH])
{
    WCHAR color[MSSTYLES_THEME_TOKEN_CAPACITY];
    return profile_folder(renderer,profile,folder,color);
}

HRESULT classic_theme_profile_spec(HMODULE renderer,unsigned profile,WCHAR spec[CLASSIC_THEME_SPEC_CAP])
{
    WCHAR folder[MAX_PATH],color[MSSTYLES_THEME_TOKEN_CAPACITY];
    HRESULT result=profile_folder(renderer,profile,folder,color);
    if(FAILED(result))return result;
    wcscpy(spec,folder);
    if(color[0]){
        wcscat(spec,L":");
        wcscat(spec,color);
    }
    return S_OK;
}

HRESULT classic_theme_open_profile(HMODULE renderer,unsigned profile,classic_theme_mapping *source)
{
    WCHAR folder[MAX_PATH];
    WCHAR color[MSSTYLES_THEME_TOKEN_CAPACITY];
    HRESULT result=profile_folder(renderer,profile,folder,color);
    if(FAILED(result))return result;
#ifdef STYLE_THEME_EXTERNAL_ONLY
    classic_theme_family layout;
    return classic_theme_open_folder_color(renderer,folder,color[0]?color:NULL,source,&layout);
#else
    classic_theme_family family=classic_theme_profile_family(profile),found;
    result=classic_theme_open_folder_color(renderer,folder,color[0]?color:NULL,source,&found);
    if(SUCCEEDED(result) && !classic_theme_is_folder_id(profile) && found!=family){
        classic_theme_close(source);return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    return result;
#endif
}

HRESULT classic_theme_open_selected(HMODULE renderer,classic_theme_selection selection,classic_theme_mapping *source)
{
    HRESULT result=classic_theme_open_profile(renderer,selection.id,source);
    if(SUCCEEDED(result) && source->family!=selection.family){
        classic_theme_close(source);return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    return result;
}

HRESULT classic_theme_active_selection(classic_theme_selection *selection)
{
    unsigned global;
    if(!thread_profile && read_global_profile && read_global_profile(&global))
        return classic_theme_decode_selection(global,selection)?S_OK:E_INVALIDARG;
    LONG local=thread_profile?(LONG)(thread_profile-1u):InterlockedCompareExchange(&process_profile,0,0);
    if(local<0)return S_FALSE;
#ifdef STYLE_THEME_EXTERNAL_ONLY
    return classic_theme_decode_selection((unsigned)local,selection)?S_OK:E_INVALIDARG;
#else
    *selection=(classic_theme_selection){(unsigned)local&(CLASSIC_THEME_PROFILE_CAP-1u),
        (classic_theme_family)((unsigned)local/CLASSIC_THEME_PROFILE_CAP)};
    return S_OK;
#endif
}

HRESULT classic_theme_open_active(HMODULE renderer,classic_theme_mapping *source)
{
    if(!renderer || !source || source->resources)return E_INVALIDARG;
    classic_theme_selection selection;
    HRESULT active=classic_theme_active_selection(&selection);
    if(active==S_FALSE)return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
    return FAILED(active)?active:classic_theme_open_selected(renderer,selection,source);
}
#ifndef STYLE_THEME_EXTERNAL_ONLY
static void legacy_common_control_profiles(classic_theme_family family,classic_theme *theme)
{
    classic_control_presentation *controls=&theme->controls;
    if(!theme->scroll_metrics.drag.scale)
        theme->scroll_metrics.drag=family==CLASSIC_THEME_WIN16?
            (style_scroll_drag){STYLE_SCROLL_DRAG_LOGICAL,4,1}:(style_scroll_drag){STYLE_SCROLL_DRAG_BAR,8,2};
    if(family==CLASSIC_THEME_WIN16 && !theme->scroll_metrics.initial_repeat_ms){
        theme->scroll_metrics.initial_repeat_ms=200;
        theme->scroll_metrics.repeat_ms=50;
    }
    style_line_profile line=family==CLASSIC_THEME_WIN16?STYLE_LINE_FLAT:STYLE_LINE_RELIEF;
    if(family==CLASSIC_THEME_WIN16 && !controls->control_font_points)controls->control_font_points=12;
    if(!controls->push)controls->push=family==CLASSIC_THEME_WIN16?STYLE_PUSH_STEPPED:STYLE_PUSH_RELIEF;
    if(!controls->group)controls->group=line;
    if(!controls->edit)controls->edit=line;
    if(!controls->native_edge)controls->native_edge=line;
    if(!controls->separator)controls->separator=line;
    if(!controls->tab)controls->tab=line;
    if(!controls->header)controls->header=line;
    if(!controls->trackbar)controls->trackbar=family==CLASSIC_THEME_WIN16?STYLE_TRACKBAR_OUTLINED:STYLE_TRACKBAR_RELIEF;
    if(family==CLASSIC_THEME_WIN2K)controls->choice_fallback=CLASSIC_CHOICE_SYMBOLS;
    if(!controls->choice_metrics.width)controls->choice_metrics=family==CLASSIC_THEME_WIN16?
        (style_choice_metrics){14,13,4,STYLE_CHOICE_DPI}:
        (style_choice_metrics){13,13,0,STYLE_CHOICE_FONT_GAP|STYLE_CHOICE_ALIGN};
    if(family==CLASSIC_THEME_WIN16 && !controls->updown.outline && !controls->updown.padding && !controls->updown.crop)
        controls->updown=(style_arrow_button_metrics){1,1,3};
    if(!controls->updown_mode)
        controls->updown_mode=family==CLASSIC_THEME_WIN16?CLASSIC_UPDOWN_ART:CLASSIC_UPDOWN_RECOLOR;
}

static HRESULT open_embedded(HMODULE renderer,classic_theme_family family,classic_theme_mapping *source)
{
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(PCWSTR)renderer,&renderer))
        return HRESULT_FROM_WIN32(GetLastError());
    classic_theme_mapping candidate={.resources=renderer,.family=family};
    HRESULT result=classic_theme_read(renderer,L"NormalSize",L"NormalColor",&candidate.model);
    if(SUCCEEDED(result))*source=candidate;
    else FreeLibrary(renderer);
    return result;
}

static HRESULT open_legacy_packaged(HMODULE renderer,classic_theme_family family,
    BOOL embedded,classic_theme_mapping *source)
{
    HRESULT result=classic_theme_open_profile(renderer,(unsigned)family,source);
    if(embedded && (result==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND) || result==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)))
        return open_embedded(renderer,family,source);
    return result;
}

HRESULT classic_theme_open_packaged(HMODULE renderer,classic_theme_family family,BOOL embedded,
    classic_theme_mapping *source)
{
    if(!renderer || !source || source->resources || (unsigned)family>CLASSIC_THEME_WIN2K)
        return E_INVALIDARG;
    classic_theme_selection selection;
    HRESULT active=classic_theme_active_selection(&selection);
    if(FAILED(active))return active;
    if(active==S_OK && selection.id>=CLASSIC_THEME_PROFILE_FIRST_CUSTOM)
        return classic_theme_open_selected(renderer,selection,source);
    return open_legacy_packaged(renderer,family,embedded,source);
}
#endif

DWORD classic_theme_attachment_layout(HMODULE renderer,enum classic_window_provider layout,classic_theme_mapping *source)
{
#ifdef STYLE_THEME_EXTERNAL_ONLY
    (void)layout;
    HRESULT result=classic_theme_open_active(renderer,source);
#else
    if(!renderer || !source || source->resources ||
       (layout!=CLASSIC_WINDOW_PROVIDER_FULL_CLIENT && layout!=CLASSIC_WINDOW_PROVIDER_NONCLIENT))
        return ERROR_RESOURCE_DATA_NOT_FOUND;
    const classic_theme_family legacy=layout==CLASSIC_WINDOW_PROVIDER_FULL_CLIENT?CLASSIC_THEME_WIN16:CLASSIC_THEME_WIN2K;
    classic_theme_selection selection;
    HRESULT active=classic_theme_active_selection(&selection);
    if(active==S_FALSE){
        (void)open_legacy_packaged(renderer,legacy,TRUE,source);
        legacy_common_control_profiles(legacy,&source->model);
        return ERROR_SUCCESS;
    }
    if(FAILED(active))return ERROR_RESOURCE_DATA_NOT_FOUND;
    HRESULT result=classic_theme_open_selected(renderer,selection,source);
    if(selection.id==(unsigned)legacy && selection.family==legacy &&
       (result==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND) || result==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)))
        result=open_embedded(renderer,legacy,source);
    if(SUCCEEDED(result) && selection.id<CLASSIC_THEME_PROFILE_FIRST_CUSTOM)
        legacy_common_control_profiles(selection.family,&source->model);
#endif
    return SUCCEEDED(result)?ERROR_SUCCESS:ERROR_RESOURCE_DATA_NOT_FOUND;
}

HRESULT classic_theme_open_dialog(HMODULE renderer,classic_theme_mapping *source)
{
    if(!renderer || !source || source->resources)return E_INVALIDARG;
#ifdef STYLE_THEME_EXTERNAL_ONLY
    return classic_theme_open_active(renderer,source);
#else
    classic_theme_selection selection;
    HRESULT active=classic_theme_active_selection(&selection);
    if(FAILED(active))return active;
    if(active==S_FALSE)return classic_theme_open_packaged(renderer,CLASSIC_THEME_WIN2K,TRUE,source);
    return classic_theme_open_selected(renderer,selection,source);
#endif
}

HRESULT classic_theme_dialog_resources(HMODULE module,HMODULE *resources,classic_dialog_metrics *metrics)
{
    classic_theme_mapping source={0};
    HRESULT result=classic_theme_open_dialog(module,&source);
    if(result==S_OK){
        *resources=source.resources;
        *metrics=source.model.dialog_metrics;
    }else classic_theme_close(&source);
    return result;
}

classic_dialog_metrics classic_theme_dialog_metrics(HMODULE module)
{
    DWORD prior=GetLastError();
    classic_dialog_metrics metrics={0};
    classic_theme_mapping source={0};
    if(SUCCEEDED(classic_theme_open_dialog(module,&source))){
        metrics=source.model.dialog_metrics;
        classic_theme_close(&source);
    }
    SetLastError(prior);
    return metrics;
}

int classic_scroll_nominal(classic_scroll_metrics metrics,enum classic_scroll_extent_source fallback,
    const RECT *bar,BOOL vertical,UINT dpi)
{
    return style_scroll_nominal(metrics,(enum style_scroll_extent_source)fallback,bar,vertical,dpi);
}
