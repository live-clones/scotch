/* Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
**
** This file is part of the Scotch software package for static mapping,
** graph partitioning and sparse matrix ordering.
**
** This software is governed by the CeCILL-C license under French law
** and abiding by the rules of distribution of free software. You can
** use, modify and/or redistribute the software under the terms of the
** CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
** URL: "http://www.cecill.info".
**
** As a counterpart to the access to the source code and rights to copy,
** modify and redistribute granted by the license, users are provided
** only with a limited warranty and the software's author, the holder of
** the economic rights, and the successive licensors have only limited
** liability.
**
** In this respect, the user's attention is drawn to the risks associated
** with loading, using, modifying and/or developing or reproducing the
** software by the user in light of its specific status of free software,
** that may mean that it is complicated to manipulate, and that also
** therefore means that it is reserved for developers and experienced
** professionals having in-depth computer knowledge. Users are therefore
** encouraged to load and test the software's suitability as regards
** their requirements in conditions enabling the security of their
** systems and/or data to be ensured and, more generally, to use and
** operate it in the same conditions as regards security.
**
** The fact that you are presently reading this means that you have had
** knowledge of the CeCILL-C license and that you accept its terms.
*/
/************************************************************/
/**                                                        **/
/**   NAME       : library_dgraph_quotient.c               **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                                                        **/
/**   FUNCTION   : This module is the API for the          **/
/**                distributed graph quotienting routine   **/
/**                of the libSCOTCH library.               **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 09 mar 2026     **/
/**                                 to   : 22 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include "module.h"
#include "common.h"
#include "context.h"
#include "dgraph.h"
#include "dgraph_quotient.h"
#include "ptscotch.h"

/*************************************/
/*                                   */
/* This routine is the C API for     */
/* the distributed graph quotienting */
/* routine.                          */
/*                                   */
/*************************************/

/*+ This routine creates a distributed quotient graph
*** from the given fine graph and the provided mapping
*** array.
*** It returns:
*** - 0  : if the quotient graph has been created.
*** - 1  : on error.
+*/

int
SCOTCH_dgraphQuotient (
SCOTCH_Dgraph * const       flibgrafptr,          /*+ Graph to quotient                                      +*/
const SCOTCH_Num            coarvertnbr,          /*+ User-provided number of coarse vertices                +*/
SCOTCH_Num * const          coargsttab,           /*+ Pointer to un-based user-provided fine to coarse array +*/
SCOTCH_Dgraph * const       clibgrafptr)          /*+ Quotient graph structure to fill                       +*/
{
  CONTEXTDECL         (flibgrafptr);
  Dgraph *            finegrafptr;
  Dgraph *            coargrafptr;
  int                 o;

  if (CONTEXTINIT (flibgrafptr) != 0) {
    errorPrint (STRINGIFY (SCOTCH_dgraphQuotient) ": cannot initialize context");
    return (1);
  }

  finegrafptr = (Dgraph *) CONTEXTGETOBJECT (flibgrafptr);
  coargrafptr = (Dgraph *) CONTEXTOBJECT (clibgrafptr);

#ifdef SCOTCH_DEBUG_LIBRARY1
  MPI_Comm_compare (finegrafptr->proccomm, coargrafptr->proccomm, &o);
  if ((o != MPI_IDENT) && (o != MPI_CONGRUENT)) {
    errorPrint (STRINGIFY (SCOTCH_dgraphQuotient) ": communicators are not congruent");
    CONTEXTEXIT (flibgrafptr);
    return (1);
  }
#endif /* SCOTCH_DEBUG_LIBRARY1 */

  o = (dgraphQuotient (finegrafptr, coargrafptr, coargsttab, coarvertnbr, CONTEXTGETDATA (flibgrafptr)) != 0) ? 1 : 0;

  CONTEXTEXIT (flibgrafptr);

  return (o);
}
