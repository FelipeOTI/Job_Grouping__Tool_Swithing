#include "ConsHandlerRF_Job.hpp"
#include "vardata_tosp.hpp"
#include "scip/scip.h"
#include "scip/scip_cons.h"

#include <iostream>

#define SAMEDIFF_DEBUG

////////////////////////////////////////////////////////////
// Constraint Creation
////////////////////////////////////////////////////////////
SCIP_RETCODE SCIPcreateConsSamediffTosp(
    SCIP* scip,
    SCIP_CONS** cons,
    const char* name,
    int job1,
    int job2,
    SCIP_Bool same
)
{
    SCIP_ConsData* consdata;

    SCIP_CALL( SCIPallocBlockMemory(scip, &consdata) );

    consdata->job1 = job1;
    consdata->job2 = job2;
    consdata->same = same;

    SCIP_CONSHDLR* conshdlr =
        SCIPfindConshdlr(scip, "samediff");

    SCIP_CALL(
        SCIPcreateCons(
            scip,
            cons,
            name,
            conshdlr,
            consdata,
            FALSE,   // initial
            FALSE,   // separate
            FALSE,   // enforce
            FALSE,   // check
            TRUE,    // propagate
            TRUE,    // local   <-- MUST BE TRUE
            FALSE,   // modifiable
            FALSE,   // dynamic
            FALSE,   // removable
            TRUE     // stickingatnode <-- IMPORTANT
        )
    );

    return SCIP_OKAY;
}


// Destructor Constraint Handler
SCIP_DECL_CONSDELETE(ConshdlrSamediff::scip_delete)
{
    SCIPfreeBlockMemory(scip, consdata);
    return SCIP_OKAY;
}

////////////////////////////////////////////////////////////
// PROPAGATION
////////////////////////////////////////////////////////////

SCIP_DECL_CONSPROP(ConshdlrSamediff::scip_prop)
{
    *result = SCIP_DIDNOTFIND;

    for(int c = 0; c < nconss; ++c)
    {
        SCIP_CONS* cons = conss[c];
        SCIP_ConsData* data =
            (SCIP_ConsData*) SCIPconsGetData(cons);

        int job1 = data->job1;
        int job2 = data->job2;
        SCIP_Bool same = data->same;

        int nvars = SCIPgetNVars(scip);
        SCIP_VAR** vars = SCIPgetVars(scip);

        for(int v = 0; v < nvars; ++v)
        {
            SCIP_VAR* var = vars[v];

            if( SCIPvarGetLbLocal(var) > 0.5 )
                continue;

            SCIP_VARDATA* vardata =
                (SCIP_VARDATA*) SCIPvarGetData(var);

            if(vardata == nullptr)
                continue;

            const std::vector<int>& jobs =
                vardata->jobsCovered;

            bool covers1 = false;
            bool covers2 = false;

            for(int j : jobs)
            {
                if(j == job1) covers1 = true;
                if(j == job2) covers2 = true;
            }

            bool violation = false;

            if(same)
            {
                if(covers1 != covers2)
                    violation = true;
            }
            else
            {
                if(covers1 && covers2)
                    violation = true;
            }

            if(violation)
            {
                SCIP_Bool infeasible;
                SCIP_Bool fixed;

                SCIP_CALL(
                    SCIPfixVar(
                        scip,
                        var,
                        0.0,
                        &infeasible,
                        &fixed
                    )
                );

                if(infeasible)
                {
                    *result = SCIP_CUTOFF;
                    return SCIP_OKAY;
                }

                if(fixed)
                    *result = SCIP_REDUCEDDOM;
            }
        }
    }

    return SCIP_OKAY;
}


////////////////////////////////////////////////////////////
// NOT USED
////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////
// TRANSFORM
////////////////////////////////////////////////////////////

SCIP_DECL_CONSTRANS(ConshdlrSamediff::scip_trans)
{
    SCIP_ConsData* sourcedata =
        (SCIP_ConsData*) SCIPconsGetData(sourcecons);

    SCIP_ConsData* targetdata = nullptr;

    SCIP_CALL( SCIPallocBlockMemory(scip, &targetdata) );

    targetdata->job1 = sourcedata->job1;
    targetdata->job2 = sourcedata->job2;
    targetdata->same = sourcedata->same;

    SCIP_CALL( SCIPcreateCons(
        scip,
        targetcons,
        SCIPconsGetName(sourcecons),
        conshdlr,
        targetdata,
        SCIPconsIsInitial(sourcecons),
        SCIPconsIsSeparated(sourcecons),
        SCIPconsIsEnforced(sourcecons),
        SCIPconsIsChecked(sourcecons),
        SCIPconsIsPropagated(sourcecons),
        SCIPconsIsLocal(sourcecons),
        SCIPconsIsModifiable(sourcecons),
        SCIPconsIsDynamic(sourcecons),
        SCIPconsIsRemovable(sourcecons),
        SCIPconsIsStickingAtNode(sourcecons)
    ));

    return SCIP_OKAY;
}

////////////////////////////////////////////////////////////
// ENFORCE LP
////////////////////////////////////////////////////////////

SCIP_DECL_CONSENFOLP(ConshdlrSamediff::scip_enfolp)
{
    *result = SCIP_FEASIBLE;
    return SCIP_OKAY;
}

////////////////////////////////////////////////////////////
// ENFORCE PSEUDO
////////////////////////////////////////////////////////////

SCIP_DECL_CONSENFOPS(ConshdlrSamediff::scip_enfops)
{
    *result = SCIP_FEASIBLE;
    return SCIP_OKAY;
}

////////////////////////////////////////////////////////////
// CHECK
////////////////////////////////////////////////////////////

SCIP_DECL_CONSCHECK(ConshdlrSamediff::scip_check)
{
    *result = SCIP_FEASIBLE;
    return SCIP_OKAY;
}

////////////////////////////////////////////////////////////
// LOCK
////////////////////////////////////////////////////////////

SCIP_DECL_CONSLOCK(ConshdlrSamediff::scip_lock)
{
    return SCIP_OKAY;
}