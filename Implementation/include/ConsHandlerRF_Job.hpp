#ifndef CONS_SAMEDIFF_TOSP_HPP
#define CONS_SAMEDIFF_TOSP_HPP

#include "objscip/objscip.h"
#include "scip/pub_var.h"

////////////////////////////////////////////////////////////
// Constraint Data
////////////////////////////////////////////////////////////

struct SCIP_ConsData
{
    int job1;
    int job2;
    SCIP_Bool same;
};

////////////////////////////////////////////////////////////
// Constraint Creation Function
////////////////////////////////////////////////////////////

SCIP_RETCODE SCIPcreateConsSamediffTosp(
    SCIP* scip,
    SCIP_CONS** cons,
    const char* name,
    int job1,
    int job2,
    SCIP_Bool same
);

////////////////////////////////////////////////////////////
// Constraint Handler Class
////////////////////////////////////////////////////////////

class ConshdlrSamediff : public scip::ObjConshdlr
{
public:

    ConshdlrSamediff(SCIP* scip)
    : ObjConshdlr(
        scip,
        "samediff",
        "SAME/DIFFER branching constraints",
        0,      // sepapriority
        0,      // enfopriority
        0,      // checkpriority
        -1,     // sepafreq
        1,      // propfreq
        1,      // eagerfreq
        -1,     // maxprerounds  <-- ADD THIS
        FALSE,  // delaysepa
        FALSE,  // delayprop
        TRUE,   // needscons (should be TRUE like binpacking)
        SCIP_PROPTIMING_BEFORELP,
        SCIP_PRESOLTIMING_FAST
    )
    {}

    virtual SCIP_DECL_CONSPROP(scip_prop);
    virtual SCIP_DECL_CONSDELETE(scip_delete);

    // Not used
    virtual SCIP_DECL_CONSTRANS(scip_trans);
    virtual SCIP_DECL_CONSENFOLP(scip_enfolp);
    virtual SCIP_DECL_CONSENFOPS(scip_enfops);
    virtual SCIP_DECL_CONSCHECK(scip_check);
    virtual SCIP_DECL_CONSLOCK(scip_lock);
};

#endif