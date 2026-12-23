#ifndef ARCHIVE_H
#define ARCHIVE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ARCHIVE_UNKNOWN,
    ARCHIVE_ZIP
} Archive_Type;

typedef enum {
    ARCHIVE_OK = 0,
    ARCHIVE_ERROR = -1,
    ARCHIVE_INVALID = -2,
    ARCHIVE_NOT_FOUND = -3,
    ARCHIVE_MEMORY_ERROR = -4,
    ARCHIVE_LIMIT_EXCEEDED = -5,
    ARCHIVE_CORRUPTED = -6
} Archive_Result;

typedef struct {
    void *handle;
    Archive_Type type;
} Archive;

typedef struct {
    char name[512];
    uint64_t compressedSize;
    uint64_t uncompressedSize;
    uint32_t crc32;
    uint32_t externalAttributes;
} Archive_Entry;

int AutumnAPI_Archive_Open(Archive *archive, const char *path);
void AutumnAPI_Archive_Close(Archive *archive);

int AutumnAPI_Archive_Find(Archive *archive, const char *name, Archive_Entry *entry);
int AutumnAPI_Archive_First(Archive *archive, Archive_Entry *entry);
int AutumnAPI_Archive_Next(Archive *archive, Archive_Entry *entry);

int AutumnAPI_Archive_Read(Archive *archive, const Archive_Entry *entry, void **data, size_t *size);

#ifdef __cplusplus
}
#endif

#endif
