//
// User data: the already-loaded user tables for one run.  This is runtime data
// (parsed user spectra / user profile files and the compiled expression source),
// not an input table, so it is kept apart from the input parameters.

#ifndef VENTUSGEN_IO_INPUT_USER_DATA_H
#define VENTUSGEN_IO_INPUT_USER_DATA_H

#include <string>

#include "../../dataframe/dataframe.h"

namespace ventusgen {
    struct UserData
    {
        DataFrame model_df {};
        DataFrame profile_df {};
        std::string expr {};
    };
}

#endif // VENTUSGEN_IO_INPUT_USER_DATA_H
