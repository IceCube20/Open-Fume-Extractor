#pragma once
#include <string.h>
#ifdef _MSC_VER
#define strcasecmp _stricmp
#else
#include_next <strings.h>
#endif
