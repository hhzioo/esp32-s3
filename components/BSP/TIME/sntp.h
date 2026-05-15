#ifndef SNTP_H
#define SNTP_H


#include <stdbool.h>
#include <stddef.h>
#include <sys/time.h>


void sntp_client_init(void);
void sntp_sync_time(struct timeval *tv);
bool sntp_get_time_string(char *buf, size_t size);

#endif 