// The system bool: physac.h's own "enum bool" is an int, and the bool of the
// C++ source that calls this one is not.
#include <stdbool.h>
#ifndef _STDBOOL_H
#define _STDBOOL_H
#endif

#define PHYSAC_STANDALONE
#define PHYSAC_NO_THREADS
#define PHYSAC_IMPLEMENTATION
#include <physac.h>
