/* The data consumer object: PDF contexts write through it.  BSD-2-Clause. */
#ifndef PCG_CONSUMER_H
#define PCG_CONSUMER_H
#include "pcg_obj.h"
struct pcg_data_consumer { PCG_OBJ_HEAD void *info; pcg_data_consumer_callbacks cb; };
#endif
