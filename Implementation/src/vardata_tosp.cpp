#include "vardata_tosp.hpp"


/* Deletion callback */
SCIP_DECL_VARDELTRANS(varDelTransTosp)
{
    if (*vardata != nullptr)
    {
        // This frees the struct itself.
        // std::vector destructor runs automatically.
        delete *vardata;
        *vardata = nullptr;
    }
    return SCIP_OKAY;
}
