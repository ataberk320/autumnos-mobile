
#ifndef PKGLOADER_H
#define PKGLOADER_H

#include <stddef.h>
#include <SymbolTable/table.h>

#define PKG_MAX_DEPENDENCIES 64

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PKG_UNKNOWN,
    PKG_ATM,
    PKG_ANDROID_COMPATIBLE
} Type;

typedef enum {
    PKG_OK = 0,
    PKG_ERROR = -1,
    PKG_INVALID = -2,
    PKG_UNSUPPORTED = -3
} PKG_Result;

typedef struct {
    char name[256];
} PKG_Dependency;

typedef struct {
    Type type;

    char name[256];
    char packageId[256];
    char version[64];
    char icon[512];
    char arch[32];
    char entry[512];

    PKG_Dependency dependencies[PKG_MAX_DEPENDENCIES];
    size_t dependencyCount;
} PKG_Info;

Type PackageLdr_Parse(const char *path);

int PackageLdr_Inspect(
    SYM_TAB *symb,
    const char *path,
    PKG_Info *info
);

int PackageLdr_Extract(
    SYM_TAB *symb,
    const char *archivePath,
    const char *destination,
    const PKG_Info *info
);

int PackageLdr_Install(SYM_TAB *symb, const char *path);
int PackageLdr_Uninstall(const char *packageId);

int ATM_Reader_Inspect(
    SYM_TAB *symb,
    const char *path,
    PKG_Info *info
);

int ATM_Validator_Validate(
    SYM_TAB *symb,
    const char *path,
    PKG_Info *info
);

int ATM_Dependency_Validate(PKG_Info *info);

#ifdef __cplusplus
}
#endif

#endif

