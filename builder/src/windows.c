#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <wchar.h>
#include "builder.h"
#include "embedded.h"

#define ID_GD 100
#define ID_OUTPUT 101
#define ID_BUILD 102
#define ID_CANCEL 103
#define ID_HELP 104
#define WM_PROGRESS (WM_APP+1)
#define WM_FINISHED (WM_APP+2)
static HWND window,gd_edit,output_edit,gd_button,output_button,build_button,cancel_button,status,bar;
static HANDLE worker;
static LONG cancel_requested;
static int close_when_done;
static int output_used;
static const wchar_t title[]=L"Initial D GBA Tour ROM Builder 0.8.0";
static int dpi=96;
static HINSTANCE instance;
static HFONT body_font,heading_font,small_font;
static HBRUSH background,field_background;
static wchar_t gd_path[32768],output_path[32768];
static int scale(int x) { return MulDiv(x,dpi,96); }
static void wide(const char *s,wchar_t *out,int capacity) {
    if (!MultiByteToWideChar(CP_UTF8,0,s,-1,out,capacity)) out[0]=0;
}
static HWND control(const wchar_t *type,const wchar_t *text,DWORD style,
                    int x,int y,int w,int h,int id,HFONT font) {
    HWND c=CreateWindowExW(0,type,text,WS_CHILD|WS_VISIBLE|style,scale(x),scale(y),scale(w),scale(h),
        window,(HMENU)(INT_PTR)id,instance,NULL);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE); return c;
}
static void update_buttons(int busy) {
    EnableWindow(gd_button,!busy); EnableWindow(output_button,!busy);
    EnableWindow(build_button,!busy && !output_used && gd_path[0] && output_path[0]);
    EnableWindow(cancel_button,busy);
}
static void select_file(int saving) {
    /* A cancelled dialog must never change either path seen by the worker. */
    wchar_t choice[32768];
    OPENFILENAMEW d={0};
    d.lStructSize=sizeof(d);
    d.hwndOwner=window;
    d.lpstrFile=choice;
    d.nMaxFile=sizeof(choice)/sizeof(choice[0]);
    d.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
    if (saving) {
        wcscpy(choice,output_path[0]?output_path:L"InitialD-GBA-Tour-v0.8.0-Audio-Rival.gba");
        d.lpstrFilter=L"Game Boy Advance ROM (*.gba)\0*.gba\0";
        d.lpstrDefExt=L"gba";
        d.lpstrTitle=L"Choose a new .gba filename";
        d.Flags|=OFN_NOTESTFILECREATE;
    } else {
        wcscpy(choice,gd_path);
        d.lpstrFilter=L"GD image (*.chd)\0*.chd\0All files\0*.*\0";
        d.lpstrTitle=L"Select your original gds-0033.chd";
        d.Flags|=OFN_FILEMUSTEXIST;
    }
    if (!(saving?GetSaveFileNameW(&d):GetOpenFileNameW(&d))) {
        DWORD error=CommDlgExtendedError();
        if (error) {
            wchar_t msg[144];
            swprintf(msg,144,L"Could not select the file (0x%lX). Try a shorter path.",error);
            MessageBoxW(window,msg,title,MB_OK|MB_ICONERROR);
        }
        return;
    }
    if (saving) {
        const wchar_t *base=choice+d.nFileOffset;
        const wchar_t *ext=wcsrchr(base,L'.');
        if (!ext || ext==base || _wcsicmp(ext,L".gba") || wcschr(base,L':')) {
            MessageBoxW(window,L"Choose a new filename ending in .gba.",title,MB_OK|MB_ICONWARNING);
            return;
        }
        /* This check is for feedback only. The core creates the file exclusively. */
        if (GetFileAttributesW(choice)!=INVALID_FILE_ATTRIBUTES || GetLastError()!=ERROR_FILE_NOT_FOUND) {
            MessageBoxW(window,L"That filename is in use or unavailable. Choose a different one.",
                        title,MB_OK|MB_ICONWARNING);
            return;
        }
        wcscpy(output_path,choice);
        output_used=0;
        SetWindowTextW(output_edit,output_path);
    } else {
        wcscpy(gd_path,choice);
        SetWindowTextW(gd_edit,gd_path);
    }
    SendMessageW(bar,PBM_SETPOS,0,0);
    update_buttons(0);
    if (!gd_path[0]) SetWindowTextW(status,L"Select your original gds-0033.chd.");
    else if (!output_path[0] || output_used) SetWindowTextW(status,L"Choose a new .gba filename.");
    else SetWindowTextW(status,L"Ready. Click Create ROM to verify the image and build the ROM.");
}
static int progress(enum Stage stage,unsigned percent,void *data) {
    unsigned *last=data;
    unsigned value=((unsigned)stage<<16)|percent;
    if (*last!=value) { *last=value; PostMessageW(window,WM_PROGRESS,(WPARAM)percent,(LPARAM)stage); }
    return InterlockedCompareExchange(&cancel_requested,0,0)==0;
}
static DWORD WINAPI run_worker(LPVOID unused) {
    (void)unused; unsigned last=~0u;
    int result=builder_run_memory(gd_path,embedded_package,embedded_package_size,output_path,progress,&last);
    PostMessageW(window,WM_FINISHED,(WPARAM)result,0); return 0;
}
static void start_build(void) {
    if (worker || output_used || !gd_path[0] || !output_path[0]) return;
    InterlockedExchange(&cancel_requested,0); close_when_done=0;
    update_buttons(1); SendMessageW(bar,PBM_SETPOS,0,0);
    SetWindowTextW(status,L"Checking files...");
    worker=CreateThread(NULL,0,run_worker,NULL,0,NULL);
    if (!worker) {
        update_buttons(0); SetWindowTextW(status,L"Could not start. Please try again.");
    } else SetFocus(cancel_button);
}
static void cancel_build(void) {
    if (!worker) return;
    InterlockedExchange(&cancel_requested,1); EnableWindow(cancel_button,FALSE);
    SetWindowTextW(status,L"Cancelling safely...");
}
static LRESULT CALLBACK proc(HWND h,UINT message,WPARAM w,LPARAM l) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case ID_GD: if (!worker) select_file(0); break;
        case ID_OUTPUT: if (!worker) select_file(1); break;
        case ID_BUILD: start_build(); break;
        case IDCANCEL:
        case ID_CANCEL: cancel_build(); break;
        case ID_HELP:
            MessageBoxW(h,
                L"1. Click Browse and select your original gds-0033.chd.\r\n"
                L"2. Click Save as and choose a new .gba filename.\r\n"
                L"3. Click Create ROM and wait for verification.\r\n\r\n"
                L"The supported image is 236,940,011 bytes. Its contents must match too.\r\n"
                L"The EXE uses your image to restore the encrypted fan port included inside.\r\n"
                L"Everything runs offline. The original GD image stays unchanged.\r\n\r\n"
                L"1. Browse를 눌러 원본 gds-0033.chd 파일을 선택하세요.\r\n"
                L"2. Save as를 눌러 새 .gba 파일 이름을 지정하세요.\r\n"
                L"3. Create ROM을 누르고 검증이 끝날 때까지 기다리세요.\r\n\r\n"
                L"원본 이미지의 크기(236,940,011바이트)와 내용이 모두 일치해야 합니다.\r\n"
                L"원본을 사용해 실행 파일에 포함된 암호화된 이식판을 복원합니다.\r\n"
                L"모든 작업은 오프라인에서 진행되며 기존 파일은 변경하지 않습니다.\r\n\r\n"
                L"Back up your saves and set the cartridge save type to Flash 128 KiB.\r\n"
                L"저장 파일을 백업하고 카트리지 저장 방식을 Flash 128 KiB로 지정하세요.",
                L"Help / 사용법 · Initial D GBA Tour 0.8.0",MB_OK|MB_ICONINFORMATION);
            break;
        }
        return 0;
    case WM_PROGRESS: {
        wchar_t stage[128],line[192]; wide(builder_stage((enum Stage)l),stage,128);
        swprintf(line,192,L"%ls   %u%%",stage,(unsigned)w);
        if (!InterlockedCompareExchange(&cancel_requested,0,0)) SetWindowTextW(status,line);
        SendMessageW(bar,PBM_SETPOS,w,0); return 0;
    }
    case WM_FINISHED: {
        if (!worker) return 0;
        WaitForSingleObject(worker,INFINITE);
        CloseHandle(worker);
        worker=NULL;
        if (w==RESULT_OK || w==RESULT_OUTPUT_EXISTS) output_used=1;
        update_buttons(0);
        wchar_t text[512];
        wide(builder_message((int)w),text,512);
        SetWindowTextW(status,text);
        if (close_when_done) { DestroyWindow(h); return 0; }
        if (w==RESULT_OK) {
            wchar_t success[768];
            swprintf(success,768,L"%ls\r\n\r\nUse Flash 128 KiB for cartridge saves.\r\n"
                L"저장 방식을 Flash 128 KiB로 지정하세요.",text);
            MessageBoxW(h,success,title,MB_OK|MB_ICONINFORMATION);
        } else if (w!=RESULT_CANCELLED) {
            MessageBoxW(h,text,title,MB_OK|MB_ICONERROR);
        }
        SetFocus(output_used?output_button:build_button);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc=(HDC)w;
        if ((HWND)l==gd_edit || (HWND)l==output_edit) {
            SetTextColor(dc,RGB(249,251,255)); SetBkColor(dc,RGB(25,41,61)); return (LRESULT)field_background;
        }
        SetTextColor(dc,RGB(222,234,252)); SetBkColor(dc,RGB(13,23,36)); return (LRESULT)background;
    }
    case WM_CLOSE:
        if (worker) { close_when_done=1; cancel_build(); } else DestroyWindow(h);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,message,w,l);
}
int WINAPI wWinMain(HINSTANCE current,HINSTANCE previous,LPWSTR command,int show) {
    (void)previous; (void)command; instance=current;
    SetProcessDPIAware(); HDC dc=GetDC(NULL); if (dc) { dpi=GetDeviceCaps(dc,LOGPIXELSX); ReleaseDC(NULL,dc); }
    INITCOMMONCONTROLSEX icc={sizeof(icc),ICC_PROGRESS_CLASS}; InitCommonControlsEx(&icc);
    background=CreateSolidBrush(RGB(13,23,36)); field_background=CreateSolidBrush(RGB(25,41,61));
    body_font=CreateFontW(-scale(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    heading_font=CreateFontW(-scale(25),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    small_font=CreateFontW(-scale(12),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    WNDCLASSW wc={0}; wc.lpfnWndProc=proc; wc.hInstance=instance;
    wc.lpszClassName=L"InitialDGbaTourBuilder080"; wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    wc.hbrBackground=background; if (!RegisterClassW(&wc)) return 1;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT rect={0,0,scale(740),scale(595)}; AdjustWindowRect(&rect,style,FALSE);
    window=CreateWindowExW(0,wc.lpszClassName,title,style,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,instance,NULL);
    if (!window) return 1;
    control(L"STATIC",L"INITIAL D GBA TOUR ROM BUILDER",0,28,22,680,36,0,heading_font);
    control(L"STATIC",L"v 0.8.0     |     Audio + Rival     |     Windows x64     |     Offline",0,30,62,680,22,0,body_font);
    control(L"STATIC",L"Choose your original gds-0033.chd (236,940,011 bytes).\r\n"
        L"The builder checks the entire image before restoring the included encrypted ROM.",0,30,99,680,48,0,body_font);
    control(L"STATIC",L"1   ORIGINAL GD IMAGE",0,30,163,660,20,0,small_font);
    gd_edit=control(L"EDIT",L"",ES_READONLY|ES_AUTOHSCROLL|WS_BORDER,30,189,570,29,0,body_font);
    gd_button=control(L"BUTTON",L"Browse...",WS_TABSTOP,612,188,98,31,ID_GD,body_font);
    control(L"STATIC",L"2   SAVE A NEW GBA ROM",0,30,237,660,20,0,small_font);
    output_edit=control(L"EDIT",L"",ES_READONLY|ES_AUTOHSCROLL|WS_BORDER,30,263,570,29,0,body_font);
    output_button=control(L"BUTTON",L"Save as...",WS_TABSTOP,612,262,98,31,ID_OUTPUT,body_font);
    build_button=control(L"BUTTON",L"Create ROM",BS_DEFPUSHBUTTON|WS_TABSTOP,30,319,194,38,ID_BUILD,body_font);
    cancel_button=control(L"BUTTON",L"Cancel",WS_TABSTOP,236,319,110,38,ID_CANCEL,body_font);
    control(L"BUTTON",L"Help / 사용법",WS_TABSTOP,546,319,164,38,ID_HELP,body_font);
    bar=control(PROGRESS_CLASSW,L"",PBS_SMOOTH,30,380,680,12,0,body_font);
    SendMessageW(bar,PBM_SETRANGE32,0,100); SendMessageW(bar,PBM_SETBARCOLOR,0,RGB(70,209,249));
    SendMessageW(bar,PBM_SETBKCOLOR,0,RGB(36,54,78));
    status=control(L"STATIC",L"Select your GD image and a new output filename to begin.",0,30,405,680,48,0,body_font);
    control(L"STATIC",L"Set the cartridge save type to Flash 128 KiB (1 Mbit).\r\n"
        L"카트리지 저장 방식을 Flash 128 KiB로 지정하세요.",0,30,457,680,42,0,body_font);
    control(L"STATIC",L"Back up your saves before switching builds.  기존 저장 파일을 백업하세요.",0,30,505,680,24,0,body_font);
    control(L"STATIC",L"Unofficial fan project by Bangoo. Independent of SEGA and Nintendo.\r\n"
        L"Your GD image stays on your computer. Existing files are never replaced.",0,30,545,680,36,0,small_font);
    update_buttons(0); ShowWindow(window,show); UpdateWindow(window);
    MSG msg; int ret;
    while ((ret=GetMessageW(&msg,NULL,0,0))>0) {
        if (!IsDialogMessageW(window,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    DeleteObject(body_font); DeleteObject(heading_font); DeleteObject(small_font);
    DeleteObject(field_background); DeleteObject(background);
    return ret<0?1:0;
}
