#ifndef PLUTOGFX_PATH_H
#define PLUTOGFX_PATH_H

#include "plutogfx.h"
#include "plutogfx-array.h"
#include "plutogfx-atomic.h"

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_path_element_t, plutogfx_path_element_array_t);

struct _plutogfx_path {
    plutogfx_ref_count_t ref_count;
    int num_points;
    plutogfx_point_t start_point;
    plutogfx_path_element_array_t elements;
};

#endif // PLUTOGFX_PATH_H
