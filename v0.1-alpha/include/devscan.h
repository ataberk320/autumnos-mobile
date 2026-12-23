#ifndef DEVSCAN_H
#define DEVSCAN_H

#include <stddef.h>

int chkdrm(char *buf, size_t max_l, char *connector_buf, size_t connector_max_l, int *gpu_available);
int chk_ethint(char *buf, size_t max_l);
int chk_sndev(char *buf, size_t max_l);

#endif
int chk_autumn_storage(void);
