#pragma once
#include <stdbool.h>
#include <stdio.h>
typedef bool (*SaveWriter)(FILE *,const void *);
bool WriteSave(const char *path,SaveWriter writer,const void *data);
