#include <unistd.h>
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include "io.h"

int _mp4_RdCallback(int64_t offset, void *buffer, size_t size, void *token)
{
    if (!token || (!buffer && size > 0) || offset < 0 || size > INT_MAX)
        return 0;

    int fd = *(int *)token;

    if (fd < 0)
        return 0;

    if (_AutumnSys_ioLseek(fd, (off_t)offset, SEEK_SET) < 0)
        return 0;

    size_t total = 0;

    while (total < size) {
        ssize_t r = _AutumnSys_ioRead(fd, (char *)buffer + total, size - total);

        if (r <= 0)
            return 0;

        total += (size_t)r;
    }

    return (int)total;
}
