#include "../include/Archive.h"
#include "../include/SymbolTable/table.h"
#include <minizip/unzip.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define ARCHIVE_MAX_ENTRY_SIZE (512ULL * 1024ULL * 1024ULL)

extern SYM_TAB* symb;

int AutumnAPI_Archive_Open(Archive *archive, const char *path) {
	unzFile handle;

	if (!archive || !path || !*path)
		return ARCHIVE_INVALID;

	archive->handle = NULL;
	archive->type = ARCHIVE_UNKNOWN;

	handle = unzOpen64(path);

	if (!handle) return ARCHIVE_ERROR;
	
	archive->handle = (void *)handle;
	archive->type = ARCHIVE_ZIP;

	return ARCHIVE_OK;
}

void AutumnAPI_Archive_Close(Archive *archive) {
	if (!archive) return;

	if (archive->handle && archive->type == ARCHIVE_ZIP) unzClose((unzFile)archive->handle);

	archive->handle = NULL;
	archive->type = ARCHIVE_UNKNOWN;
}

static int AutumnAPI_Archive_GetCurrent(unzFile handle, Archive_Entry *entry) {
	unz_file_info64 info;

	if (!handle || !entry) return ARCHIVE_INVALID;
	
	memset(entry, 0, sizeof(*entry));

	if (unzGetCurrentFileInfo64(
            handle,
            &info,
            entry->name,
            sizeof(entry->name),
            NULL, 0, NULL, 0) != UNZ_OK)
        	return ARCHIVE_CORRUPTED;

    	if (info.size_filename >= sizeof(entry->name))
        	return ARCHIVE_LIMIT_EXCEEDED;

	entry->name[sizeof(entry->name) -1] = '\0';
	entry->compressedSize = info.compressed_size;
	entry->uncompressedSize = info.uncompressed_size;
	entry->crc32 = info.crc;
     entry->externalAttributes = info.external_fa;
     entry->externalAttributes = info.external_fa;

	return ARCHIVE_OK;
}

int AutumnAPI_Archive_First(Archive *archive, Archive_Entry *entry) {
	unzFile handle;
	if (!archive || !archive->handle ||
        	archive->type != ARCHIVE_ZIP || !entry)
        	return ARCHIVE_INVALID;

	handle = (unzFile)archive->handle;

	if (unzGoToFirstFile(handle) != UNZ_OK)
		return ARCHIVE_NOT_FOUND;

	return AutumnAPI_Archive_GetCurrent(handle,entry);
}

int AutumnAPI_Archive_Next(Archive *archive, Archive_Entry *entry) {
    unzFile handle;

    if (!archive || !archive->handle ||
        archive->type != ARCHIVE_ZIP || !entry)
        return ARCHIVE_INVALID;

    handle = (unzFile)archive->handle;

    if (unzGoToNextFile(handle) != UNZ_OK)
        return ARCHIVE_NOT_FOUND;

    return AutumnAPI_Archive_GetCurrent(handle, entry);
}

int AutumnAPI_Archive_Find(Archive *archive, const char *name, Archive_Entry *entry) {
    unzFile handle;
    unz_file_info64 info;

    if (!archive || !archive->handle ||
        archive->type != ARCHIVE_ZIP ||
        !name || !*name || !entry)
        return ARCHIVE_INVALID;

    handle = (unzFile)archive->handle;

    if (unzLocateFile(handle, name, 1) != UNZ_OK)
        return ARCHIVE_NOT_FOUND;

    if (unzGetCurrentFileInfo64(
            handle, &info, entry->name,
            sizeof(entry->name), NULL, 0, NULL, 0) != UNZ_OK)
        return ARCHIVE_CORRUPTED;

    if (info.size_filename >= sizeof(entry->name))
        return ARCHIVE_LIMIT_EXCEEDED;

    entry->name[sizeof(entry->name) - 1] = '\0';
    entry->compressedSize = info.compressed_size;
    entry->uncompressedSize = info.uncompressed_size;
    entry->crc32 = info.crc;
     entry->externalAttributes = info.external_fa;
     entry->externalAttributes = info.external_fa;

    return ARCHIVE_OK;
}

int AutumnAPI_Archive_Read(Archive *archive, const Archive_Entry *entry, void **data, size_t *size) {
    unzFile handle;
    unz_file_info64 info;
    unsigned char *buffer;
    uint64_t offset = 0;
    int result = ARCHIVE_ERROR;
    int closeResult;

    if (!data || !size)
        return ARCHIVE_INVALID;

    *data = NULL;
    *size = 0;

    if (!archive || !archive->handle ||
        archive->type != ARCHIVE_ZIP ||
        !entry ||
        !memchr(entry->name, '\0', sizeof(entry->name)))
        return ARCHIVE_INVALID;

    if (entry->uncompressedSize > ARCHIVE_MAX_ENTRY_SIZE ||
        entry->uncompressedSize > SIZE_MAX)
        return ARCHIVE_LIMIT_EXCEEDED;

    handle = (unzFile)archive->handle;

    if (unzLocateFile(handle, entry->name, 1) != UNZ_OK)
        return ARCHIVE_NOT_FOUND;

    if (unzGetCurrentFileInfo64(
            handle, &info, NULL, 0, NULL, 0, NULL, 0) != UNZ_OK)
        return ARCHIVE_CORRUPTED;

    if (info.uncompressed_size != entry->uncompressedSize ||
        info.compressed_size != entry->compressedSize ||
        info.crc != entry->crc32)
        return ARCHIVE_CORRUPTED;

    if (unzOpenCurrentFile(handle) != UNZ_OK)
        return ARCHIVE_CORRUPTED;

    buffer = malloc(entry->uncompressedSize ?
                    (size_t)entry->uncompressedSize : 1);

    if (!buffer) {
        unzCloseCurrentFile(handle);
        return ARCHIVE_MEMORY_ERROR;
    }

    while (offset < entry->uncompressedSize) {
        uint64_t remaining = entry->uncompressedSize - offset;
        unsigned int chunk = remaining > UINT_MAX ?
                             UINT_MAX : (unsigned int)remaining;

        int bytes = unzReadCurrentFile(
            handle, buffer + (size_t)offset, chunk);

        if (bytes <= 0)
            goto cleanup;

        offset += (uint64_t)bytes;
    }

    result = ARCHIVE_OK;

cleanup:
    closeResult = unzCloseCurrentFile(handle);

    if (result != ARCHIVE_OK || closeResult != UNZ_OK) {
        free(buffer);
        return ARCHIVE_CORRUPTED;
    }

    *data = buffer;
    *size = (size_t)entry->uncompressedSize;

    return ARCHIVE_OK;
}

void api_init(SYM_TAB* target_symb)
{
    static ARCHIVE_API archive_api = {
        .Open = AutumnAPI_Archive_Open,
        .Close = AutumnAPI_Archive_Close,
        .Find = AutumnAPI_Archive_Find,
        .First = AutumnAPI_Archive_First,
        .Next = AutumnAPI_Archive_Next,
        .Read = AutumnAPI_Archive_Read
    };

    if (target_symb)
        target_symb->zip = &archive_api;
}
