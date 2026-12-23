#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#define _CRT_SECURE_NO_WARNINGS
#include "builder.h"
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <io.h>
#include <sys/stat.h>
#define OPEN _wfopen
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#define OPEN fopen
#endif
#include "crypto.h"

typedef struct { Progress callback; void *userdata; } Job;
static void wipe(void *p, size_t n) { volatile unsigned char *v=p; while (n--) *v++=0; }
static int report(Job *j, enum Stage stage, unsigned percent) {
    return !j->callback || j->callback(stage,percent,j->userdata);
}
static int file_size(FILE *f,uint64_t *out) {
#ifdef _WIN32
    struct _stat64 s;
    if (_fstat64(_fileno(f),&s) || (s.st_mode&_S_IFMT)!=_S_IFREG || s.st_size<0) return 0;
#else
    struct stat s;
    if (fstat(fileno(f),&s) || !S_ISREG(s.st_mode) || s.st_size<0) return 0;
#endif
    *out=(uint64_t)s.st_size; return 1;
}
static int exists(const pathchar *p) {
#ifdef _WIN32
    DWORD attrs=GetFileAttributesW(p);
    return attrs!=INVALID_FILE_ATTRIBUTES;
#else
    struct stat s; return lstat(p,&s)==0;
#endif
}
static int gba_extension(const pathchar *p) {
#ifdef _WIN32
    size_t n=wcslen(p); return n>=4 && !_wcsicmp(p+n-4,L".gba");
#else
    size_t n=strlen(p);
    return n>=4 && p[n-4]=='.' && (p[n-3]=='g'||p[n-3]=='G') &&
        (p[n-2]=='b'||p[n-2]=='B') && (p[n-1]=='a'||p[n-1]=='A');
#endif
}


static int matches(const unsigned char digest[32], const char *hex) {
    const char digits[]="0123456789abcdef";
    for(unsigned i=0;i<32;i++)
        if(digits[digest[i]>>4]!=hex[2*i] || digits[digest[i]&15]!=hex[2*i+1]) return 0;
    return 1;
}
/* Validate the actual image and derive the fan package key in one pass. */
static int read_disc(const pathchar *path,const unsigned char *salt,unsigned char key[32],Job *j) {
    FILE *f=OPEN(path,PATH_TEXT("rb"));
    uint64_t size;
    if(!f) return RESULT_GD_INVALID;
    int result=RESULT_GD_INVALID;
    if(file_size(f,&size) && size==GD_SIZE) {
        unsigned char buf[65536], digest[32];
        void *ctx=input_new(salt);
        if(!ctx) { fclose(f); return RESULT_MEMORY; }
        unsigned total=0;
        while(total<GD_SIZE) {
            if(!report(j,STAGE_GD,1+(unsigned)((uint64_t)total*69/GD_SIZE))) {
                result=RESULT_CANCELLED; break;
            }
            const size_t chunk=(GD_SIZE-total)<sizeof(buf)?GD_SIZE-total:sizeof(buf);
            if(fread(buf,1,chunk,f)!=chunk) break;
            input_add(ctx,buf,chunk);
            total+=(unsigned)chunk;
        }
        input_end(ctx,digest,key);
        if(total==GD_SIZE && fgetc(f)==EOF && !ferror(f) && matches(digest,GD_SHA256)) result=RESULT_OK;
        wipe(buf,sizeof(buf)); wipe(digest,sizeof(digest));
    }
    fclose(f);
    return result;
}
/* Publish a completely written, flushed ROM without replacing any existing file.
   A sibling .partial file may remain if the OS/process is abruptly terminated. */
static int save_new(const pathchar *output,const unsigned char *rom,Job *j) {
    int result=RESULT_OUTPUT;
#ifdef _WIN32
    size_t len=wcslen(output);
    wchar_t *temp=calloc(len+64,sizeof(wchar_t)); if (!temp) return RESULT_MEMORY;
    unsigned char random[12];
    if (BCryptGenRandom(NULL,random,sizeof(random),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) { free(temp); return RESULT_OUTPUT; }
    wcscpy(temp,output); wcscat(temp,L".");
    for (unsigned i=0;i<sizeof(random);i++) swprintf(temp+len+1+2*i,3,L"%02x",random[i]);
    wcscat(temp,L".partial");
    HANDLE f=CreateFileW(temp,GENERIC_READ|GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) { free(temp); return RESULT_OUTPUT; }
    for (unsigned off=0;off<ROM_SIZE;off+=262144) {
        if (!report(j,STAGE_SAVE,95+off*4u/ROM_SIZE)) { result=RESULT_CANCELLED; goto fail; }
        DWORD count=0;
        if (!WriteFile(f,rom+off,262144,&count,NULL) || count!=262144) goto fail;
    }
    if (!FlushFileBuffers(f) || !SetFilePointerEx(f,(LARGE_INTEGER){0},NULL,FILE_BEGIN)) goto fail;
    unsigned char check[16384];
    for (unsigned off=0;off<ROM_SIZE;off+=sizeof(check)) {
        DWORD count=0;
        if (!ReadFile(f,check,sizeof(check),&count,NULL) || count!=sizeof(check)
            || memcmp(check,rom+off,sizeof(check))) goto fail;
    }
    if (!CloseHandle(f)) { f=INVALID_HANDLE_VALUE; goto fail; }
    f=INVALID_HANDLE_VALUE;
    if (!report(j,STAGE_SAVE,99)) { result=RESULT_CANCELLED; goto fail; }
    if (!MoveFileExW(temp,output,MOVEFILE_WRITE_THROUGH)) {
        DWORD err=GetLastError();
        if (err==ERROR_ALREADY_EXISTS || err==ERROR_FILE_EXISTS || exists(output)) result=RESULT_OUTPUT_EXISTS;
        goto fail;
    }
    free(temp); return RESULT_OK;
fail:
    if (f!=INVALID_HANDLE_VALUE) CloseHandle(f);
    DeleteFileW(temp); free(temp); return result;
#else
    size_t len=strlen(output);
    char *temp=malloc(len+32); if (!temp) return RESULT_MEMORY;
    snprintf(temp,len+32,"%s.partial.XXXXXX",output);
    int fd=mkstemp(temp); if (fd<0) { free(temp); return RESULT_OUTPUT; }
    for (unsigned off=0;off<ROM_SIZE;) {
        if (!report(j,STAGE_SAVE,95+off*4u/ROM_SIZE)) { result=RESULT_CANCELLED; goto fail; }
        size_t chunk=ROM_SIZE-off; if (chunk>262144) chunk=262144;
        ssize_t n=write(fd,rom+off,chunk);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) goto fail;
        off+=(unsigned)n;
    }
    if (fsync(fd) || lseek(fd,0,SEEK_SET)!=0) goto fail;
    unsigned char check[16384];
    for (unsigned off=0;off<ROM_SIZE;) {
        size_t chunk=ROM_SIZE-off;
        if (chunk>sizeof(check)) chunk=sizeof(check);
        ssize_t n=read(fd,check,chunk);
        if (n<0 && errno==EINTR) continue;
        if (n<=0 || memcmp(check,rom+off,(size_t)n)) goto fail;
        off+=(unsigned)n;
    }
    if (close(fd)) { fd=-1; goto fail; } fd=-1;
    if (!report(j,STAGE_SAVE,99)) { result=RESULT_CANCELLED; goto fail; }
#ifdef __APPLE__
    if (renamex_np(temp,output,RENAME_EXCL)) { if (errno==EEXIST) result=RESULT_OUTPUT_EXISTS; goto fail; }
    free(temp); return RESULT_OK;
#else
    /* link is an atomic no-replace publication on the same filesystem. */
    if (link(temp,output)) { if (errno==EEXIST) result=RESULT_OUTPUT_EXISTS; goto fail; }
    unlink(temp); free(temp); return RESULT_OK;
#endif
fail:
    if (fd>=0) close(fd);
    unlink(temp); free(temp); return result;
#endif
}

static int builder_run_impl(const pathchar *gd,const pathchar *package,
                            const unsigned char *memory,size_t memory_size,
                            const pathchar *output,Progress callback,void *userdata) {
    Job job={callback,userdata};
    unsigned char header[HEADER_SIZE],tag[16],key[32]={0},digest[32];
    unsigned char *owned_cipher=NULL,*plain=NULL; const unsigned char *cipher=NULL; FILE *f=NULL;
    int result=RESULT_PACKAGE_INVALID; uint64_t size;
    if (!report(&job,STAGE_CHECK,0)) return RESULT_CANCELLED;
    if (!gba_extension(output)) return RESULT_OUTPUT_EXTENSION;
    if (exists(output)) return RESULT_OUTPUT_EXISTS;
    if (memory) {
        if (memory_size!=HEADER_SIZE+ROM_SIZE+16u) goto done;
        memcpy(header,memory,HEADER_SIZE);
    } else {
        f=OPEN(package,PATH_TEXT("rb")); if (!f) return RESULT_PACKAGE_MISSING;
        if (!file_size(f,&size) || size!=HEADER_SIZE+ROM_SIZE+16u ||
            fread(header,1,HEADER_SIZE,f)!=HEADER_SIZE) goto done;
    }
    if (memcmp(header,"IDGT080\001",8)) goto done;
    result=read_disc(gd,header+8,key,&job); if (result) goto done;
    result=RESULT_MEMORY; plain=malloc(ROM_SIZE);
    if (!plain) goto done;
    if (memory) {
        cipher=memory+HEADER_SIZE;
        memcpy(tag,memory+HEADER_SIZE+ROM_SIZE,16);
        if (!report(&job,STAGE_PACKAGE,80)) { result=RESULT_CANCELLED; goto done; }
    } else {
        owned_cipher=malloc(ROM_SIZE); if (!owned_cipher) goto done;
        cipher=owned_cipher;
        result=RESULT_PACKAGE_INVALID;
        for (unsigned off=0;off<ROM_SIZE;off+=262144) {
            if (!report(&job,STAGE_PACKAGE,70+off*10u/ROM_SIZE)) { result=RESULT_CANCELLED; goto done; }
            if (fread(owned_cipher+off,1,262144,f)!=262144) goto done;
        }
        if (fread(tag,1,16,f)!=16 || fgetc(f)!=EOF || ferror(f)) goto done;
        fclose(f); f=NULL;
    }
    result=RESULT_CANCELLED; if (!report(&job,STAGE_DECRYPT,82)) goto done;
    result=RESULT_AUTHENTICATION; if (!open_rom(key,header,cipher,tag,plain,ROM_SIZE)) goto done;
    result=RESULT_CANCELLED; if (!report(&job,STAGE_VERIFY,90)) goto done;
    result=RESULT_ROM_INVALID;
    hash_rom(plain,ROM_SIZE,digest);
    if (!matches(digest,ROM_SHA256)) goto done;
    result=RESULT_CANCELLED; if (!report(&job,STAGE_SAVE,95)) goto done;
    result=save_new(output,plain,&job);
    if (!result) (void)report(&job,STAGE_DONE,100);
done:
    if (f) fclose(f);
    wipe(key,32); wipe(digest,32);
    if (plain) { wipe(plain,ROM_SIZE); free(plain); }
    free(owned_cipher); return result;
}
int builder_run(const pathchar *gd,const pathchar *package,const pathchar *output,
                Progress callback,void *userdata) {
    return builder_run_impl(gd,package,NULL,0,output,callback,userdata);
}
int builder_run_memory(const pathchar *gd,const unsigned char *package,size_t size,
                       const pathchar *output,Progress callback,void *userdata) {
    if (!package) return RESULT_PACKAGE_INVALID;
    return builder_run_impl(gd,NULL,package,size,output,callback,userdata);
}
const char *builder_stage(enum Stage s) {
    static const char *names[]={"Checking files", "Reading gds-0033.chd", "Reading data package",
        "Authenticating and restoring", "Verifying v0.8.0 ROM", "Saving ROM", "Complete"};
    return s>=STAGE_CHECK && s<=STAGE_DONE ? names[s] : "Working";
}
const char *builder_message(int code) {
    static const char *messages[]={
        "ROM created. SHA-256 matches the verified v0.8.0 build.",
        "ROM data is unavailable. Download a fresh copy of the program.",
        "ROM data is invalid, truncated or damaged. Download a fresh copy of the program.",
        "Memory or cryptographic provider could not be initialized.",
        "Choose the original gds-0033.chd (236,940,011 bytes). Its size and SHA-256 must both match.",
        "The bundled game data failed authentication. No ROM was saved.",
        "ROM checksum failed. No ROM was saved.",
        "Cannot save ROM. Choose a writable local folder with at least 40 MB free.",
        "Cancelled. No new ROM was published.",
        "Output already exists. Choose a new name. Existing files are never replaced.",
        "Choose an output filename ending in .gba."
    };
    return code>=0 && code<(int)(sizeof(messages)/sizeof(messages[0])) ? messages[code] : "Unknown error";
}
