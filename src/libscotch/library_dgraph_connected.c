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
/**   NAME       : library_dgraph_connected.c              **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module is the API for the          **/
/**                distributed graph connected component   **/
/**                computation routine of the libSCOTCH    **/
/**                library.                                **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 dec 2026     **/
/**                                 to   : 28 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include "module.h"
#include "common.h"
#include "context.h"
#include "dgraph.h"
#include "dgraph_connected.h"
#include "ptscotch.h"

/**************************************/
/*                                    */
/* This routine is the C API for the  */
/* distributed connected component    */
/* routine.                           */
/*                                    */
/**************************************/

/*+ This routine computes the connected
*** components of the given distributed
*** graph, possibly restricted to the
*** vertices of the same part. Components
*** are numbered from 0, in ascending order
*** of the smallest global index of their
*** vertices.
*** It returns:
*** - 0   : if the components have been computed.
*** - !0  : on error.
+*/

int
SCOTCH_dgraphConnected (
const SCOTCH_Dgraph * const libgrafptr,           /*+ Distributed graph to process           +*/
const SCOTCH_Num * const    partloctab,           /*+ Un-based local part array, or NULL     +*/
SCOTCH_Num * const          compglbptr,           /*+ Pointer to global number of components +*/
SCOTCH_Num * const          comploctab)           /*+ Un-based local component array to fill +*/
{
  CONTEXTDECL         (libgrafptr);
  Dgraph              grafdat;
  int                 o;

  if (CONTEXTINIT (libgrafptr) != 0) {
    errorPrint (STRINGIFY (SCOTCH_dgraphConnected) ": cannot initialize context");
    return (1);
  }

  grafdat = *((const Dgraph *) CONTEXTGETOBJECT (libgrafptr)); /* Clone original graph, so that it is not modified */
  grafdat.flagval &= ~DGRAPHFREEALL;              /* Never free existing fields                                    */

  o = dgraphConnected (&grafdat,
                       ((partloctab == NULL) || ((void *) partloctab == (void *) libgrafptr))
                         ? NULL
                         : (const Gnum *) partloctab - grafdat.baseval, /* TRICK: reference to graph means no part array */
                       (Gnum *) compglbptr, (Gnum *) comploctab - grafdat.baseval, CONTEXTGETDATA (libgrafptr));

  dgraphExit (&grafdat);                          /* Free ghost edge arrays if any */

  CONTEXTEXIT (libgrafptr);

  return (o);
}
