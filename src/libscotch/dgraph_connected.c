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
/**   NAME       : dgraph_connected.c                      **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module computes the connected      **/
/**                components of a distributed graph,      **/
/**                possibly restricted to the vertices     **/
/**                of the same part.                       **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 22 dec 2026     **/
/**                                 to   : 30 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This algorithm combines the local     **/
/**                  contraction of the distributed        **/
/**                  union-find algorithm that comes       **/
/**                  from:                                 **/
/**                  "A scalable parallel union-find       **/
/**                  algorithm for distributed memory      **/
/**                  computers", F. Manne and M. M. A.     **/
/**                  Patwary, Proc. PPAM 2009, LNCS 6067,  **/
/**                  pp 186-195, 2010.                     **/
/**                  with the hooking and pointer jumping  **/
/**                  rounds of the algorithm that comes    **/
/**                  from:                                 **/
/**                  "An O(log n) parallel connectivity    **/
/**                  algorithm", Y. Shiloach and U.        **/
/**                  Vishkin, J. of Algorithms, 3 (1),     **/
/**                  pp 57-67, 1982, as simplified in:     **/
/**                  "FastSV: A distributed-memory         **/
/**                  connected component algorithm with    **/
/**                  fast convergence", Y. Zhang, A. Azad  **/
/**                  and Z. Hu, Proc. SIAM PP 2020,        **/
/**                  pp 46-57, 2020.                       **/
/**                  The choice between both, depending    **/
/**                  on edge locality, is inspired by:     **/
/**                  "An adaptive parallel algorithm for   **/
/**                  computing connected components", C.   **/
/**                  Jain, P. Flick, T. Pan, O. Green and  **/
/**                  S. Aluru, IEEE Trans. on Parallel     **/
/**                  and Distributed Systems, 28 (9),      **/
/**                  pp 2428-2439, 2017.                   **/
/**                                                        **/
/**                # Vertex labels always decrease, and    **/
/**                  the label of every vertex is always   **/
/**                  the global number of a vertex of the  **/
/**                  same component, not greater than its  **/
/**                  own. Quotient graphs number their     **/
/**                  vertices in the same order as their   **/
/**                  smallest fine vertices.               **/
/**                  Consequently, components are          **/
/**                  numbered in ascending order of their  **/
/**                  smallest vertex, as in                **/
/**                  graphConnected(), whatever the        **/
/**                  number of processes and threads.      **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#define SCOTCH_DGRAPH_CONNECTED

#include "module.h"
#include "common.h"
#include "comm.h"
#include "graph.h"
#include "graph_connected.h"
#include "dgraph.h"
#include "dgraph_connected.h"
#include "dgraph_quotient.h"

/****************************************/
/*                                      */
/* The communication handling routines. */
/*                                      */
/****************************************/

/* This routine sets a sequential graph view of
** the local part of the given distributed graph,
** with ghost edges. Since graphConnected() only
** follows edges from their end of greater index,
** ghost vertices are never accessed by it.
** It returns:
** - void  : in all cases.
*/

static
void
dgraphConnectedView (
const Dgraph * restrict const dgrfptr,
Graph * restrict const        cgrfptr)
{
  memSet (cgrfptr, 0, sizeof (Graph));
  cgrfptr->baseval = dgrfptr->baseval;
  cgrfptr->vertnbr = dgrfptr->vertlocnbr;
  cgrfptr->vertnnd = dgrfptr->vertlocnnd;
  cgrfptr->verttax = dgrfptr->vertloctax;
  cgrfptr->vendtax = dgrfptr->vendloctax;
  cgrfptr->edgenbr = dgrfptr->edgelocnbr;
  cgrfptr->edgetax = dgrfptr->edgegsttax;
}

/* This routine shares the given error flag
** with all processes when debugging is enabled.
** It is used after local operations which may
** fail, such as memory allocations, when the
** next collective communication cannot carry
** the error flag. Else, error handling is
** "best effort": the process which failed
** returns on its own.
** It returns:
** - 0   : if no process failed.
** - !0  : on error.
*/

#ifdef SCOTCH_DEBUG_DGRAPH2

static
int
dgraphConnectedCheck (
const Dgraph * restrict const grafptr,
const int                     cheklocval)
{
  int                 chekglbval;

  if (MPI_Allreduce ((void *) &cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedCheck: communication error");
    chekglbval = 1;
  }

  return (chekglbval);
}

#else /* SCOTCH_DEBUG_DGRAPH2 */

#define dgraphConnectedCheck(grafptr,cheklocval) (cheklocval)

#endif /* SCOTCH_DEBUG_DGRAPH2 */

/* This routine sends an array of pairs of
** Gnum values, sorted by ascending first
** value, to the processes owning the first
** value with respect to the given vertex
** range array. The given error flag is
** shared with all processes, so that all
** give up when any of them failed before.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedSend (
const Dgraph * restrict const grafptr,            /*+ Graph providing the communicator            +*/
const Cnum * restrict const   procvrttab,         /*+ Vertex range array of destination processes +*/
Gnum * const                  dsnddattab,         /*+ Array of sorted pairs to send [norestrict]  +*/
const Gnum                    dsndnbr,            /*+ Number of pairs to send                     +*/
Gnum ** const                 drcvdatptr,         /*+ Pointer to array of received pairs, to free +*/
Gnum * const                  drcvnbrptr,         /*+ Pointer to number of received pairs         +*/
const int                     cheklocval)         /*+ Error flag of caller                        +*/
{
  Cnum * restrict     dsndcnttab;                 /* Count array for sent data         */
  Cnum * restrict     dsnddsptab;                 /* Displacement array for sent data  */
  Cnum * restrict     drcvcnttab;                 /* Count array for received data     */
  Cnum * restrict     drcvdsptab;                 /* Displacement array for sent data  */
  Cnum                dsnddspval;
  Cnum                drcvdspval;
  Gnum *              drcvdattab;                 /* Array of received data [norestrict] */
  Gnum                dsndnum;
  int                 procnum;
  int                 chekglbval;

  const int           procglbnbr = grafptr->procglbnbr;

  if (memAllocGroup ((void **) (void *)
                     &dsndcnttab, (size_t) (procglbnbr * 2 * sizeof (Cnum)),
                     &drcvcnttab, (size_t) (procglbnbr * 2 * sizeof (Cnum)),
                     &dsnddsptab, (size_t) (procglbnbr     * sizeof (Cnum)),
                     &drcvdsptab, (size_t) (procglbnbr     * sizeof (Cnum)), NULL) == NULL) {
    errorPrint ("dgraphConnectedSend: out of memory (1)");
    chekglbval = 1;
  }
  else
    chekglbval = 0;
  if (dgraphConnectedCheck (grafptr, chekglbval) != 0) { /* Error flag cannot be carried without count arrays */
    if (dsndcnttab != NULL)
      memFree (dsndcnttab);
    return (1);
  }

  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    dsndcnttab[2 * procnum]     = 0;
    dsndcnttab[2 * procnum + 1] = (Cnum) cheklocval; /* Share error flag with all processes */
  }
  for (dsndnum = 0, procnum = 0; dsndnum < dsndnbr; dsndnum ++) { /* Pairs are sorted, hence grouped by process */
    while (dsnddattab[2 * dsndnum] >= (Gnum) procvrttab[procnum + 1])
      procnum ++;
#ifdef SCOTCH_DEBUG_DGRAPH2
    if ((procnum >= procglbnbr) || (dsnddattab[2 * dsndnum] < (Gnum) procvrttab[procnum])) {
      errorPrint ("dgraphConnectedSend: internal error");
      memFree    (dsndcnttab);                    /* Free group leader */
      return (1);
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    dsndcnttab[2 * procnum] += 2;                 /* Two values per pair */
  }

  if (MPI_Alltoall (dsndcnttab, 2, CNUM_MPI, drcvcnttab, 2, CNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedSend: communication error (1)");
    memFree    (dsndcnttab);
    return (1);
  }

  for (procnum = 0, chekglbval = 0; procnum < procglbnbr; procnum ++)
    chekglbval |= (int) drcvcnttab[2 * procnum + 1];
  if (chekglbval != 0) {                          /* If some process failed, all give up */
    memFree (dsndcnttab);
    return  (1);
  }

  for (procnum = 0, dsnddspval = drcvdspval = 0; procnum < procglbnbr; procnum ++) {
    dsndcnttab[procnum] = dsndcnttab[2 * procnum]; /* Compact count arrays in place */
    drcvcnttab[procnum] = drcvcnttab[2 * procnum];
    dsnddsptab[procnum] = dsnddspval;
    drcvdsptab[procnum] = drcvdspval;
    dsnddspval += dsndcnttab[procnum];
    drcvdspval += drcvcnttab[procnum];
  }

  if ((drcvdattab = memAlloc ((size_t) drcvdspval * sizeof (Gnum))) == NULL) {
    errorPrint ("dgraphConnectedSend: out of memory (2)");
    chekglbval = 1;
  }
  if (dgraphConnectedCheck (grafptr, chekglbval) != 0) {
    if (drcvdattab != NULL)
      memFree (drcvdattab);
    memFree (dsndcnttab);
    return  (1);
  }

  if (commAlltoallv (dsnddattab, dsndcnttab, dsnddsptab, GNUM_MPI,
                     drcvdattab, drcvcnttab, drcvdsptab, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedSend: communication error (2)");
    memFree    (drcvdattab);
    memFree    (dsndcnttab);
    return (1);
  }

  memFree (dsndcnttab);

  *drcvdatptr = drcvdattab;
  *drcvnbrptr = (Gnum) (drcvdspval / 2);

  return (0);
}

/* This routine replaces every global vertex
** number of the given query array by the
** data associated with this vertex by its
** owner process. Queries can be in any order,
** and duplicate queries are sent only once.
** The given error flag is shared with all
** processes, so that all give up when any
** of them failed before.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedFetch (
const Dgraph * restrict const grafptr,            /*+ Graph whose vertices are queried         +*/
const Gnum * restrict const   dataloctax,         /*+ Based array of data of local vertices    +*/
Gnum * restrict const         quertab,            /*+ Global vertex numbers, replaced by data  +*/
const Gnum                    quernbr,            /*+ Number of queries                        +*/
const int                     cheklocval)         /*+ Error flag of caller                     +*/
{
  Gnum * restrict     sorttab;                    /* Array of (query, index) pairs             */
  Gnum *              dsnddattab;                 /* Unique queries, then replies [norestrict] */
  Gnum *              drcvdattab;                 /* Received queries, then data [norestrict]  */
  Cnum * restrict     dsndcnttab;                 /* Count array for sent data                 */
  Cnum * restrict     dsnddsptab;                 /* Displacement array for sent data          */
  Cnum * restrict     drcvcnttab;                 /* Count array for received data             */
  Cnum * restrict     drcvdsptab;                 /* Displacement array for received data      */
  Cnum                dsnddspval;
  Cnum                drcvdspval;
  Gnum                dsndnbr;
  Gnum                dsndnum;
  Gnum                drcvnum;
  Gnum                quernum;
  int                 procnum;
  int                 chekglbval;

  const int           procglbnbr = grafptr->procglbnbr;
  const Gnum          vertlocadj = (Gnum) grafptr->procvrttab[grafptr->proclocnum] - grafptr->baseval;

  if (memAllocGroup ((void **) (void *)
                     &dsndcnttab, (size_t) (procglbnbr * 2 * sizeof (Cnum)),
                     &drcvcnttab, (size_t) (procglbnbr * 2 * sizeof (Cnum)),
                     &dsnddsptab, (size_t) (procglbnbr     * sizeof (Cnum)),
                     &drcvdsptab, (size_t) (procglbnbr     * sizeof (Cnum)),
                     &sorttab,    (size_t) (quernbr * 2    * sizeof (Gnum)),
                     &dsnddattab, (size_t) (quernbr        * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphConnectedFetch: out of memory (1)");
    chekglbval = 1;
  }
  else
    chekglbval = 0;
  if (dgraphConnectedCheck (grafptr, chekglbval) != 0) { /* Error flag cannot be carried without count arrays */
    if (dsndcnttab != NULL)
      memFree (dsndcnttab);
    return (1);
  }

  for (quernum = 0; quernum < quernbr; quernum ++) {
    sorttab[2 * quernum]     = quertab[quernum];
    sorttab[2 * quernum + 1] = quernum;
  }
  intSort2asc1 (sorttab, quernbr);                /* Sort queries, hence group them by process */

  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    dsndcnttab[2 * procnum]     = 0;
    dsndcnttab[2 * procnum + 1] = (Cnum) cheklocval; /* Share error flag with all processes */
  }
  for (quernum = dsndnbr = 0, procnum = 0; quernum < quernbr; quernum ++) {
    Gnum                vertglbnum;

    vertglbnum = sorttab[2 * quernum];
    if ((dsndnbr > 0) && (dsnddattab[dsndnbr - 1] == vertglbnum)) /* Send duplicate queries only once */
      continue;
    while (vertglbnum >= (Gnum) grafptr->procvrttab[procnum + 1])
      procnum ++;
#ifdef SCOTCH_DEBUG_DGRAPH2
    if ((procnum >= procglbnbr) || (vertglbnum < (Gnum) grafptr->procvrttab[procnum])) {
      errorPrint ("dgraphConnectedFetch: internal error (1)");
      memFree    (dsndcnttab);
      return (1);
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    dsnddattab[dsndnbr ++] = vertglbnum;
    dsndcnttab[2 * procnum] ++;
  }

  if (MPI_Alltoall (dsndcnttab, 2, CNUM_MPI, drcvcnttab, 2, CNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedFetch: communication error (1)");
    memFree    (dsndcnttab);
    return (1);
  }

  for (procnum = 0, chekglbval = 0; procnum < procglbnbr; procnum ++)
    chekglbval |= (int) drcvcnttab[2 * procnum + 1];
  if (chekglbval != 0) {                          /* If some process failed, all give up */
    memFree (dsndcnttab);
    return  (1);
  }

  for (procnum = 0, dsnddspval = drcvdspval = 0; procnum < procglbnbr; procnum ++) {
    dsndcnttab[procnum] = dsndcnttab[2 * procnum]; /* Compact count arrays in place */
    drcvcnttab[procnum] = drcvcnttab[2 * procnum];
    dsnddsptab[procnum] = dsnddspval;
    drcvdsptab[procnum] = drcvdspval;
    dsnddspval += dsndcnttab[procnum];
    drcvdspval += drcvcnttab[procnum];
  }

  if ((drcvdattab = memAlloc ((size_t) drcvdspval * sizeof (Gnum))) == NULL) {
    errorPrint ("dgraphConnectedFetch: out of memory (2)");
    chekglbval = 1;
  }
  if (dgraphConnectedCheck (grafptr, chekglbval) != 0) {
    if (drcvdattab != NULL)
      memFree (drcvdattab);
    memFree (dsndcnttab);
    return  (1);
  }

  if (commAlltoallv (dsnddattab, dsndcnttab, dsnddsptab, GNUM_MPI, /* Send queries */
                     drcvdattab, drcvcnttab, drcvdsptab, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedFetch: communication error (2)");
fail:
    memFree (drcvdattab);
    memFree (dsndcnttab);
    return  (1);
  }

  for (drcvnum = 0; drcvnum < (Gnum) drcvdspval; drcvnum ++) { /* Answer queries */
    Gnum                vertlocnum;

    vertlocnum = drcvdattab[drcvnum] - vertlocadj;
#ifdef SCOTCH_DEBUG_DGRAPH2
    if ((vertlocnum < grafptr->baseval) || (vertlocnum >= grafptr->vertlocnnd)) {
      errorPrint ("dgraphConnectedFetch: internal error (2)");
      goto fail;
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    drcvdattab[drcvnum] = dataloctax[vertlocnum];
  }

  if (commAlltoallv (drcvdattab, drcvcnttab, drcvdsptab, GNUM_MPI, /* Send replies in place of queries */
                     dsnddattab, dsndcnttab, dsnddsptab, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedFetch: communication error (3)");
    goto fail;
  }

  for (quernum = 0, dsndnum = -1; quernum < quernbr; quernum ++) { /* Dispatch replies to queries */
    if ((quernum == 0) || (sorttab[2 * quernum] != sorttab[2 * quernum - 2]))
      dsndnum ++;
    quertab[sorttab[2 * quernum + 1]] = dsnddattab[dsndnum];
  }

  memFree (drcvdattab);
  memFree (dsndcnttab);

  return (0);
}

/* This routine processes an array of (global
** vertex number, value) pairs. Every pair is
** sent to the process which owns the vertex,
** which replaces the data of the vertex by the
** value if the value is smaller. Pairs aimed at
** the same vertex are first reduced to the one
** of smallest value. This routine is used to
** hook remote roots.
** The given error flag is shared with all
** processes, so that all give up when any of
** them failed before.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedPush (
const Dgraph * restrict const grafptr,            /*+ Graph whose vertices are pushed to        +*/
Gnum * restrict const         dataloctax,         /*+ Based array of data of local vertices     +*/
Gnum * restrict const         pushtab,            /*+ Array of (vertex, value) pairs; destroyed +*/
const Gnum                    pushnbr,            /*+ Number of pairs                           +*/
const int                     cheklocval)         /*+ Error flag of caller                      +*/
{
  Gnum *              drcvdattab;                 /* Array of received pairs [norestrict] */
  Gnum                drcvnbr;
  Gnum                drcvnum;
  Gnum                dsndnbr;
  Gnum                pushnum;

  const Gnum          vertlocadj = (Gnum) grafptr->procvrttab[grafptr->proclocnum] - grafptr->baseval;

  intSort2asc2 (pushtab, pushnbr);                /* Sort pairs by vertex and ascending value    */
  for (pushnum = dsndnbr = 0; pushnum < pushnbr; pushnum ++) { /* Keep smallest value per vertex */
    if ((dsndnbr > 0) && (pushtab[2 * dsndnbr - 2] == pushtab[2 * pushnum]))
      continue;
    pushtab[2 * dsndnbr]     = pushtab[2 * pushnum];
    pushtab[2 * dsndnbr + 1] = pushtab[2 * pushnum + 1];
    dsndnbr ++;
  }

  if (dgraphConnectedSend (grafptr, grafptr->procvrttab, pushtab, dsndnbr, &drcvdattab, &drcvnbr, cheklocval) != 0)
    return (1);

  for (drcvnum = 0; drcvnum < drcvnbr; drcvnum ++) {
    Gnum                vertlocnum;

    vertlocnum = drcvdattab[2 * drcvnum] - vertlocadj;
#ifdef SCOTCH_DEBUG_DGRAPH2
    if ((vertlocnum < grafptr->baseval) || (vertlocnum >= grafptr->vertlocnnd)) {
      errorPrint ("dgraphConnectedPush: internal error");
      memFree    (drcvdattab);
      return (1);
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    if (dataloctax[vertlocnum] > drcvdattab[2 * drcvnum + 1])
      dataloctax[vertlocnum] = drcvdattab[2 * drcvnum + 1];
  }

  memFree (drcvdattab);

  return (0);
}

/********************************/
/*                              */
/* The label handling routines. */
/*                              */
/********************************/

/* This routine performs pointer jumping on
** the given parent array, until every vertex
** points to a root, that is, a vertex which
** is its own parent. Parents are local or
** remote vertices of smaller global numbers.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedJump (
const Dgraph * restrict const grafptr,            /*+ Distributed graph                            +*/
Gnum * restrict const         vepagsttax)         /*+ Based parent array, of global vertex numbers +*/
{
  Gnum * restrict     quertab;                    /* Array of remote parents to query          */
  Gnum * restrict     quvetab;                    /* Local vertex of each query                */
  int                 flagglbval;                 /* Set if some label changed on some process */

  const Gnum          baseval    = grafptr->baseval;
  const Gnum          vertlocnnd = grafptr->vertlocnnd;
  const Gnum          vertlocadj = (Gnum) grafptr->procvrttab[grafptr->proclocnum] - baseval;

  if (memAllocGroup ((void **) (void *)
                     &quertab, (size_t) (grafptr->vertlocnbr * sizeof (Gnum)),
                     &quvetab, (size_t) (grafptr->vertlocnbr * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphConnectedJump: out of memory");
    dgraphConnectedFetch (grafptr, vepagsttax, NULL, 0, 1); /* Share error with all processes */
    return (1);
  }

  do {
    Gnum                vertlocnum;
    Gnum                quernbr;
    Gnum                quernum;
    int                 flaglocval;               /* Set if some local label changed */

    for (vertlocnum = baseval, flaglocval = 0, quernbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
      Gnum                vepaglbnum;             /* Global number of current ancestor */

      vepaglbnum = vepagsttax[vertlocnum];
      while (1) {                                 /* Jump as far as possible across local vertices */
        Gnum                vepalocnum;

        vepalocnum = vepaglbnum - vertlocadj;
        if ((vepalocnum < baseval) || (vepalocnum >= vertlocnnd)) { /* If ancestor is remote, query its parent */
          quertab[quernbr]    = vepaglbnum;
          quvetab[quernbr ++] = vertlocnum;
          break;
        }
        if (vepagsttax[vepalocnum] == vepaglbnum) /* If local root reached */
          break;
        vepaglbnum = vepagsttax[vepalocnum];      /* Else jump to parent of ancestor */
      }
      if (vepaglbnum != vepagsttax[vertlocnum]) {
        vepagsttax[vertlocnum] = vepaglbnum;
        flaglocval = 1;
      }
    }

    if (dgraphConnectedFetch (grafptr, vepagsttax, quertab, quernbr, 0) != 0) {
      errorPrint ("dgraphConnectedJump: cannot fetch parents");
      memFree    (quertab);
      return (1);
    }

    for (quernum = 0; quernum < quernbr; quernum ++) {
      Gnum                vertlocnum;

      vertlocnum = quvetab[quernum];
      if (vepagsttax[vertlocnum] != quertab[quernum]) { /* If remote ancestor was not a root */
        vepagsttax[vertlocnum] = quertab[quernum];
        flaglocval = 1;
      }
    }

    if (MPI_Allreduce (&flaglocval, &flagglbval, 1, MPI_INT, MPI_MAX, grafptr->proccomm) != MPI_SUCCESS) {
      errorPrint ("dgraphConnectedJump: communication error");
      memFree    (quertab);
      return (1);
    }
  } while (flagglbval != 0);                      /* Until every vertex points to a root */

  memFree (quertab);

  return (0);
}

/* This routine numbers the components from the
** given converged parent array, in which every
** vertex points to the smallest vertex of its
** component. Components are numbered in ascending
** order of their smallest vertex.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedFinish (
const Dgraph * restrict const grafptr,            /*+ Distributed graph                                  +*/
Gnum * restrict const         vepagsttax,         /*+ Based array of component roots; destroyed          +*/
Gnum * restrict const         compglbptr,         /*+ Pointer to global number of components             +*/
Gnum * restrict const         comploctax)         /*+ Based array of component indices of local vertices +*/
{
  Gnum * restrict     rootglbtab;                 /* Array of (number of roots, error flag) pairs */
  Gnum                rootlocnbr;
  Gnum                compglbnbr;
  Gnum                compnum;
  Gnum                vertlocnum;
  Gnum                quernbr;
  Gnum                quernum;
  int                 procnum;
  int                 chekglbval;
  Gnum                rootloctab[2];

  const Gnum          baseval    = grafptr->baseval;
  const Gnum          vertlocnnd = grafptr->vertlocnnd;
  const Gnum          vertlocadj = (Gnum) grafptr->procvrttab[grafptr->proclocnum] - baseval;

  chekglbval = 0;
  if ((rootglbtab = memAlloc (grafptr->procglbnbr * 2 * sizeof (Gnum))) == NULL) {
    errorPrint ("dgraphConnectedFinish: out of memory");
    chekglbval = 1;
  }
  if (dgraphConnectedCheck (grafptr, chekglbval) != 0) { /* Error flag cannot be carried without receive array */
    if (rootglbtab != NULL)
      memFree (rootglbtab);
    return (1);
  }

  for (vertlocnum = baseval, rootlocnbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
    if (vepagsttax[vertlocnum] == (vertlocnum + vertlocadj))
      rootlocnbr ++;
  }

  rootloctab[0] = rootlocnbr;
  rootloctab[1] = 0;                              /* Assume everything will be all right  */
  if (MPI_Allgather (rootloctab, 2, GNUM_MPI, rootglbtab, 2, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnectedFinish: communication error");
    memFree    (rootglbtab);
    return (1);
  }

  for (procnum = 0, compnum = compglbnbr = 0, chekglbval = 0; procnum < grafptr->procglbnbr; procnum ++) {
    if (procnum == grafptr->proclocnum)
      compnum = compglbnbr;                       /* Number of first local component */
    compglbnbr += rootglbtab[2 * procnum];
    chekglbval |= (int) rootglbtab[2 * procnum + 1];
  }
  memFree (rootglbtab);
  if (chekglbval != 0)
    return (1);

  for (vertlocnum = baseval, quernbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
    Gnum                rootglbnum;
    Gnum                rootlocnum;

    rootglbnum = vepagsttax[vertlocnum];
    rootlocnum = rootglbnum - vertlocadj;
    if (rootlocnum == vertlocnum)                 /* If vertex is a root, number its component */
      comploctax[vertlocnum] = compnum ++;
    else if ((rootlocnum >= baseval) && (rootlocnum < vertlocnnd)) /* If local root, which has a smaller index */
      comploctax[vertlocnum] = comploctax[rootlocnum];
    else {                                        /* Remote root: query its component index               */
      comploctax[vertlocnum] = ~0;                /* Mark vertex as waiting for its index                 */
      vepagsttax[baseval + quernbr ++] = rootglbnum; /* TRICK: compact queries in already-processed slots */
    }
  }

  if (dgraphConnectedFetch (grafptr, comploctax, vepagsttax + baseval, quernbr, 0) != 0) { /* Roots are always numbered */
    errorPrint ("dgraphConnectedFinish: cannot fetch component indices");
    return (1);
  }

  for (vertlocnum = baseval, quernum = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
    if (comploctax[vertlocnum] == ~0)             /* Queries are in ascending vertex order */
      comploctax[vertlocnum] = vepagsttax[baseval + quernum ++];
  }
#ifdef SCOTCH_DEBUG_DGRAPH2
  if (quernum != quernbr) {
    errorPrint ("dgraphConnectedFinish: internal error");
    return (1);
  }
#endif /* SCOTCH_DEBUG_DGRAPH2 */

  *compglbptr = compglbnbr;

  return (0);
}

/******************************************/
/*                                        */
/* The quotient graph handling routines.  */
/*                                        */
/******************************************/

/* This routine builds the quotient graph of the
** given graph with respect to the given parent
** array, in which every vertex points to a root.
** Each root becomes a coarse vertex, numbered in
** ascending order of the global numbers of the
** roots. When all roots are local, every coarse
** vertex is held by the process owning its root,
** so that no vertex or edge data has to be
** exchanged. Else, coarse vertices are spread
** evenly across processes.
** The parent array is replaced by the coarse
** vertex array, ghost vertices included.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedQuotient (
Dgraph * restrict const       finegrafptr,        /*+ Fine graph, with ghost edges                    +*/
const Gnum * restrict const   partgsttax,         /*+ Based part array, ghosts included, or NULL      +*/
Gnum * restrict const         coargsttax,         /*+ Parent array, replaced by coarse vertex array   +*/
const int                     locaval,            /*+ Set if all roots are local                      +*/
Dgraph * restrict const       coargrafptr,        /*+ Coarse graph to build                           +*/
Context * restrict const      contptr)            /*+ Execution context                               +*/
{
  Gnum * restrict     rootglbtab;                 /* Array of (number of roots, error flag) pairs */
  Cnum * restrict     coarprocvrttab;             /* Vertex range array of coarse graph           */
  Gnum * restrict     quertab;                    /* Array of remote roots to query               */
  Gnum * restrict     quvetab;                    /* Local vertex of each query                   */
  Gnum                coarvertlocnbr;
  Gnum                coarvertlocnum;
  Gnum                coarvertlocadj;
  Gnum                vertlocnum;
  Gnum                quernbr;
  Gnum                quernum;
  int                 procnum;
  int                 chekglbval;
  int                 o;

  const int           procglbnbr = finegrafptr->procglbnbr;
  const Gnum          baseval    = finegrafptr->baseval;
  const Gnum          vertlocnnd = finegrafptr->vertlocnnd;
  const Gnum          vertlocadj = (Gnum) finegrafptr->procvrttab[finegrafptr->proclocnum] - baseval;

  for (vertlocnum = baseval, coarvertlocnbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
    if (coargsttax[vertlocnum] == (vertlocnum + vertlocadj))
      coarvertlocnbr ++;
  }

  if (memAllocGroup ((void **) (void *)
                     &rootglbtab,     (size_t) (procglbnbr * 2          * sizeof (Gnum)),
                     &coarprocvrttab, (size_t) ((procglbnbr + 1)        * sizeof (Cnum)),
                     &quertab,        (size_t) (finegrafptr->vertlocnbr * sizeof (Gnum)),
                     &quvetab,        (size_t) (finegrafptr->vertlocnbr * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphConnectedQuotient: out of memory");
    chekglbval = 1;
  }
  else
    chekglbval = 0;
  if (dgraphConnectedCheck (finegrafptr, chekglbval) != 0) { /* Error flag cannot be carried without receive array */
    if (rootglbtab != NULL)
      memFree (rootglbtab);
    return (1);
  }

  {
    Gnum                rootloctab[2];

    rootloctab[0] = coarvertlocnbr;
    rootloctab[1] = 0;                            /* No error so far */
    if (MPI_Allgather (rootloctab, 2, GNUM_MPI, rootglbtab, 2, GNUM_MPI, finegrafptr->proccomm) != MPI_SUCCESS) {
      errorPrint ("dgraphConnectedQuotient: communication error");
      memFree    (rootglbtab);
      return (1);
    }
  }

  coarprocvrttab[0] = (Cnum) baseval;
  for (procnum = 0, chekglbval = 0; procnum < procglbnbr; procnum ++) {
    coarprocvrttab[procnum + 1] = coarprocvrttab[procnum] + (Cnum) rootglbtab[2 * procnum];
    chekglbval |= (int) rootglbtab[2 * procnum + 1];
  }
  if (chekglbval != 0) {
    memFree (rootglbtab);
    return  (1);
  }
  coarvertlocadj = (Gnum) coarprocvrttab[finegrafptr->proclocnum] - baseval;

  for (vertlocnum = baseval, coarvertlocnum = baseval + coarvertlocadj, quernbr = 0; /* Number coarse vertices in ascending order of roots */
       vertlocnum < vertlocnnd; vertlocnum ++) {
    Gnum                rootglbnum;
    Gnum                rootlocnum;

    rootglbnum = coargsttax[vertlocnum];
    rootlocnum = rootglbnum - vertlocadj;
    if (rootlocnum == vertlocnum)                 /* If vertex is a root, create its coarse vertex */
      coargsttax[vertlocnum] = coarvertlocnum ++;
    else if ((rootlocnum >= baseval) && (rootlocnum < vertlocnnd)) /* If local root, which has a smaller index */
      coargsttax[vertlocnum] = coargsttax[rootlocnum];
    else {                                        /* Remote root: query its coarse vertex number later */
      quertab[quernbr]    = rootglbnum;
      quvetab[quernbr ++] = vertlocnum;
    }
  }

  if (locaval == 0) {                             /* If some roots may be remote, fetch their coarse numbers */
    if (dgraphConnectedFetch (finegrafptr, coargsttax, quertab, quernbr, 0) != 0) {
      errorPrint ("dgraphConnectedQuotient: cannot fetch coarse vertex numbers");
      memFree    (rootglbtab);
      return (1);
    }
    for (quernum = 0; quernum < quernbr; quernum ++)
      coargsttax[quvetab[quernum]] = quertab[quernum];
  }
#ifdef SCOTCH_DEBUG_DGRAPH2
  else if (quernbr != 0) {
    errorPrint ("dgraphConnectedQuotient: internal error");
    memFree    (rootglbtab);
    return (1);
  }
#endif /* SCOTCH_DEBUG_DGRAPH2 */

  dgraphInit (coargrafptr, finegrafptr->proccomm);
  o = dgraphQuotient2 (finegrafptr, coargrafptr, coargsttax + baseval, /* Coarse numbers of ghost vertices are exchanged by halo */
                       (Gnum) (coarprocvrttab[procglbnbr] - coarprocvrttab[0]), (locaval != 0) ? coarprocvrttab : NULL,
                       partgsttax, (locaval != 0) ? DGRAPHQUOTIENTLOCL : DGRAPHQUOTIENTNONE, contptr);
  memFree (rootglbtab);
  if (o != 0) {
    errorPrint ("dgraphConnectedQuotient: cannot build quotient graph");
    dgraphExit (coargrafptr);
    return (1);
  }

  if (dgraphGhst (coargrafptr) != 0) {
    errorPrint ("dgraphConnectedQuotient: cannot compute ghost edge array");
    dgraphExit (coargrafptr);
    return (1);
  }

  return (0);
}

/*************************************/
/*                                   */
/* The connected component routines. */
/*                                   */
/*************************************/

/* This routine computes the connected components
** of a graph small enough to be centralized on
** all processes, by means of the sequential
** (possibly multi-threaded) algorithm.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnectedGath (
const Dgraph * restrict const grafptr,            /*+ Distributed graph                          +*/
const Gnum * restrict const   partgsttax,         /*+ Based part array, ghosts included, or NULL +*/
Gnum * restrict const         compglbptr,         /*+ Pointer to global number of components     +*/
Gnum * restrict const         comploctax,         /*+ Based array of component indices to fill   +*/
Context * restrict const      contptr)            /*+ Execution context                          +*/
{
  Dgraph              dgrfdat;                    /* Plain copy of graph, without optional arrays           */
  Graph               cgrfdat;                    /* Centralized graph                                      */
  Gnum * restrict     comptab;                    /* Component indices of all vertices of centralized graph */
  Gnum * restrict     parttab;                    /* Part array of centralized graph, if part array given   */
  Cnum * restrict     cdsptab;                    /* Un-based displacement array for part array             */
  int                 cheklocval;
  int                 procnum;

  const Gnum          baseval = grafptr->baseval;

  dgrfdat = *grafptr;                             /* No need to gather optional arrays */
  dgrfdat.veloloctax = NULL;
  dgrfdat.velolocsum = dgrfdat.vertlocnbr;
  dgrfdat.veloglbsum = dgrfdat.vertglbnbr;
  dgrfdat.vnumloctax = NULL;
  dgrfdat.vlblloctax = NULL;
  dgrfdat.edloloctax = NULL;
  if (dgraphGatherAll (&dgrfdat, &cgrfdat) != 0) {
    errorPrint ("dgraphConnectedGath: cannot build centralized graph");
    return (1);
  }

  cheklocval = 0;
  if (memAllocGroup ((void **) (void *)
                     &comptab,  (size_t) (grafptr->vertglbnbr * sizeof (Gnum)),
                     &parttab,  (size_t) (((partgsttax != NULL) ? grafptr->vertglbnbr : 0) * sizeof (Gnum)),
                     &cdsptab,  (size_t) (grafptr->procglbnbr * sizeof (Cnum)), NULL) == NULL) {
    errorPrint ("dgraphConnectedGath: out of memory");
    cheklocval = 1;
  }
  else {
    if (partgsttax != NULL) {                     /* If part array has to be centralized too */
      for (procnum = 0; procnum < grafptr->procglbnbr; procnum ++)
        cdsptab[procnum] = grafptr->procdsptab[procnum] - (Cnum) baseval;
      if (commAllgatherv ((void *) (partgsttax + baseval), (Cnum) grafptr->vertlocnbr, GNUM_MPI,
                          parttab, grafptr->proccnttab, cdsptab, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
        errorPrint ("dgraphConnectedGath: communication error (1)");
        cheklocval = 1;
      }
    }
    if ((cheklocval == 0) &&
        (graphConnected (&cgrfdat, (partgsttax != NULL) ? (parttab - baseval) : NULL,
                         compglbptr, comptab - baseval, contptr) != 0)) {
      errorPrint ("dgraphConnectedGath: cannot compute components of centralized graph");
      cheklocval = 1;
    }
    if (cheklocval == 0)                          /* Centralized vertices follow the order of processes */
      memCpy (comploctax + baseval, comptab + (grafptr->procdsptab[grafptr->proclocnum] - baseval),
              grafptr->vertlocnbr * sizeof (Gnum));
    memFree (comptab);
  }
  graphExit (&cgrfdat);

  return (dgraphConnectedCheck (grafptr, cheklocval));
}

/* This routine is the recursive core of the
** distributed connected component computation.
** At each level, it first contracts the local
** components of the current graph, which costs
** no communication. If this contraction is
** effective, the local quotient graph is built
** without exchanging vertex or edge data, and
** processed recursively. Else, hooking and
** pointer jumping rounds are performed on all
** vertices, until either labels converge or the
** number of roots is small enough for the global
** quotient graph to be built and processed
** recursively. Graphs small enough are processed
** by the sequential algorithm.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
dgraphConnected2 (
Dgraph * restrict const       grafptr,            /*+ Distributed graph, with ghost edges        +*/
const Gnum * restrict const   partgsttax,         /*+ Based part array, ghosts included, or NULL +*/
const int                     flagval,            /*+ Flags of the recursive routine             +*/
Gnum * restrict const         compglbptr,         /*+ Pointer to global number of components     +*/
Gnum * restrict const         comploctax,         /*+ Based array of component indices to fill   +*/
Context * restrict const      contptr)            /*+ Execution context                          +*/
{
  Gnum *              vepagsttab;                 /* Parent array, ghosts included [norestrict] */
  Gnum * restrict     vepagsttax;
  Gnum * restrict     pushtab;                    /* Array of hooking requests                  */
  Gnum                isolocnbr;                  /* Number of local isolated vertices          */
  Gnum                isoglbnbr;
  Gnum                vertlocnum;
  Gnum                reduloctab[3];
  Gnum                reduglbtab[3];
  int                 locaval;                    /* Set if quotient graph is local             */
  Dgraph              coargrafdat;
  Gnum *              coarcomploctab;
  int                 o;

  const Gnum                  baseval    = grafptr->baseval;
  const Gnum                  vertlocnnd = grafptr->vertlocnnd;
  const Gnum                  vertlocadj = (Gnum) grafptr->procvrttab[grafptr->proclocnum] - baseval;
  const Gnum * restrict const vertloctax = grafptr->vertloctax;
  const Gnum * restrict const vendloctax = grafptr->vendloctax;
  const Gnum * restrict const edgegsttax = grafptr->edgegsttax;

  if (grafptr->procglbnbr == 1) {                 /* If graph is not distributed, use the sequential algorithm */
    Graph               cgrfdat;

    dgraphConnectedView (grafptr, &cgrfdat);
    o = graphConnected (&cgrfdat, partgsttax, compglbptr, comploctax, contptr);
    return (o);
  }
  if ((grafptr->vertglbnbr + grafptr->edgeglbnbr) <= DGRAPHCONNECTEDGATHSIZ) /* If graph is small enough to be centralized */
    return (dgraphConnectedGath (grafptr, partgsttax, compglbptr, comploctax, contptr));

  reduloctab[0] =                                 /* No groups yet            */
  reduloctab[1] = 0;                              /* No isolated vertices yet */
  reduloctab[2] = 0;                              /* No error yet             */
  if (memAllocGroup ((void **) (void *)
                     &vepagsttab, (size_t) (grafptr->vertgstnbr     * sizeof (Gnum)),
                     &pushtab,    (size_t) (grafptr->vertlocnbr * 2 * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphConnected2: out of memory (1)");
    vepagsttax = NULL;                            /* Never used, but avoid compiler warnings */
    reduloctab[2] = 1;                            /* Share error on next collective          */
  }
  else {
    vepagsttax = vepagsttab - baseval;

    for (vertlocnum = baseval, isolocnbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) { /* Count isolated vertices */
      Gnum                edgelocnum;

      for (edgelocnum = vertloctax[vertlocnum]; edgelocnum < vendloctax[vertlocnum]; edgelocnum ++) {
        if ((partgsttax == NULL) || (partgsttax[edgegsttax[edgelocnum]] == partgsttax[vertlocnum]))
          break;
      }
      if (edgelocnum >= vendloctax[vertlocnum])   /* If no neighbor in same part */
        isolocnbr ++;
    }
    reduloctab[1] = isolocnbr;

    if ((flagval & DGRAPHCONNECTEDNOLOCL) == 0) { /* If local contraction may be useful */
      Graph               cgrfdat;
      Gnum                grplocnbr;
      Gnum                grpnum;

      dgraphConnectedView (grafptr, &cgrfdat);
      if (graphConnected (&cgrfdat, partgsttax, &grplocnbr, comploctax, contptr) != 0) { /* Use component array as temporary */
        errorPrint ("dgraphConnected2: cannot compute local components");
        reduloctab[2] = 1;
      }
      else {
        for (vertlocnum = baseval, grpnum = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
          Gnum                grpval;

          grpval = comploctax[vertlocnum];
          if (grpval == grpnum) {                 /* If first vertex of group, it is its root             */
            comploctax[baseval + grpnum ++] = vertlocnum; /* TRICK: record root in already-processed slot */
            vepagsttax[vertlocnum] = vertlocnum + vertlocadj;
          }
          else
            vepagsttax[vertlocnum] = comploctax[baseval + grpval] + vertlocadj;
        }
        reduloctab[0] = grplocnbr;
      }
    }
    else {                                        /* Every vertex is its own root */
      for (vertlocnum = baseval; vertlocnum < vertlocnnd; vertlocnum ++)
        vepagsttax[vertlocnum] = vertlocnum + vertlocadj;
      reduloctab[0] = grafptr->vertlocnbr;
    }
  }

  if (MPI_Allreduce (reduloctab, reduglbtab, 3, GNUM_MPI, MPI_SUM, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphConnected2: communication error (1)");
    reduglbtab[2] = 1;
  }
  if (reduglbtab[2] != 0) {
fail:
    if (vepagsttab != NULL)
      memFree (vepagsttab);
    return (1);
  }
  isoglbnbr = reduglbtab[1];

  if (isoglbnbr >= grafptr->vertglbnbr) {         /* If all vertices are isolated, components are trivial */
    o = dgraphConnectedFinish (grafptr, vepagsttax, compglbptr, comploctax);
    memFree (vepagsttab);
    return  (o);
  }

  locaval = 1;                                    /* Assume local quotient graph         */
  if (((flagval & DGRAPHCONNECTEDNOLOCL) != 0) || /* If local contraction not worthwhile */
      ((double) (reduglbtab[0] - isoglbnbr) > (DGRAPHCONNECTEDLOCLRAT * (double) (grafptr->vertglbnbr - isoglbnbr)))) {
    locaval = 0;                                  /* Quotient graph will not be local */

    while (1) {                                   /* Hooking and pointer jumping rounds */
      Gnum                chgelocnbr;
      Gnum                rootlocnbr;
      Gnum                pushnbr;

      if (dgraphHaloSync (grafptr, vepagsttab, GNUM_MPI) != 0) { /* Get labels of ghost vertices */
        errorPrint ("dgraphConnected2: cannot propagate labels");
        goto fail;
      }

      for (vertlocnum = baseval, chgelocnbr = pushnbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
        Gnum                edgelocnum;
        Gnum                rootglbnum;           /* Root of current vertex */
        Gnum                rootlocnum;
        Gnum                lablglbmin;           /* Smallest neighbor label */

        rootglbnum = vepagsttax[vertlocnum];
        for (edgelocnum = vertloctax[vertlocnum], lablglbmin = rootglbnum;
             edgelocnum < vendloctax[vertlocnum]; edgelocnum ++) {
          Gnum                vertgstend;

          vertgstend = edgegsttax[edgelocnum];
          if (((partgsttax == NULL) || (partgsttax[vertgstend] == partgsttax[vertlocnum])) &&
              (vepagsttax[vertgstend] < lablglbmin))
            lablglbmin = vepagsttax[vertgstend];
        }
        if (lablglbmin >= rootglbnum)             /* If no smaller label in neighborhood */
          continue;

        chgelocnbr ++;
        vepagsttax[vertlocnum] = lablglbmin;      /* Hook vertex itself                     */
        rootlocnum = rootglbnum - vertlocadj;     /* And hook its root, wherever it is held */
        if ((rootlocnum >= baseval) && (rootlocnum < vertlocnnd)) {
          if (vepagsttax[rootlocnum] > lablglbmin)
            vepagsttax[rootlocnum] = lablglbmin;
        }
        else {
          pushtab[2 * pushnbr]     = rootglbnum;
          pushtab[2 * pushnbr + 1] = lablglbmin;
          pushnbr ++;
        }
      }

      if (dgraphConnectedPush (grafptr, vepagsttax, pushtab, pushnbr, 0) != 0) {
        errorPrint ("dgraphConnected2: cannot hook remote roots");
        goto fail;
      }

      for (vertlocnum = baseval, rootlocnbr = 0; vertlocnum < vertlocnnd; vertlocnum ++) {
        if (vepagsttax[vertlocnum] == (vertlocnum + vertlocadj))
          rootlocnbr ++;
      }

      reduloctab[0] = chgelocnbr;
      reduloctab[1] = rootlocnbr;
      reduloctab[2] = 0;
      if (MPI_Allreduce (reduloctab, reduglbtab, 3, GNUM_MPI, MPI_SUM, grafptr->proccomm) != MPI_SUCCESS) {
        errorPrint ("dgraphConnected2: communication error (2)");
        goto fail;
      }

      if (reduglbtab[0] == 0) {                   /* If labels converged, every vertex points to its component root */
        o = dgraphConnectedFinish (grafptr, vepagsttax, compglbptr, comploctax);
        memFree (vepagsttab);
        return  (o);
      }

      if (dgraphConnectedJump (grafptr, vepagsttax) != 0) { /* Make every vertex point to a root */
        errorPrint ("dgraphConnected2: cannot perform pointer jumping");
        goto fail;
      }

      if ((double) (reduglbtab[1] - isoglbnbr) <= (DGRAPHCONNECTEDHOOKRAT * (double) (grafptr->vertglbnbr - isoglbnbr)))
        break;                                    /* Quotient graph is worth building */
    }
  }

  if (dgraphConnectedQuotient (grafptr, partgsttax, vepagsttax, locaval, &coargrafdat, contptr) != 0) {
    errorPrint ("dgraphConnected2: cannot build quotient graph");
    goto fail;
  }

  o = 0;
  if ((coarcomploctab = memAlloc (coargrafdat.vertlocnbr * sizeof (Gnum))) == NULL) {
    errorPrint ("dgraphConnected2: out of memory (2)");
    o = 1;
  }
  if (dgraphConnectedCheck (grafptr, o) != 0) {   /* Next collective is in recursive call */
    if (coarcomploctab != NULL)
      memFree (coarcomploctab);
    dgraphExit (&coargrafdat);
    goto fail;
  }

  o = dgraphConnected2 (&coargrafdat, NULL, (locaval != 0) ? DGRAPHCONNECTEDNOLOCL : DGRAPHCONNECTEDNONE, /* Process quotient graph */
                        compglbptr, coarcomploctab - baseval, contptr);
  if (o == 0) {                                   /* Prolong component indices to fine graph */
    if (locaval != 0) {                           /* If coarse vertices are local            */
      const Gnum          coarvertlocbas = (Gnum) coargrafdat.procvrttab[coargrafdat.proclocnum];

      for (vertlocnum = baseval; vertlocnum < vertlocnnd; vertlocnum ++)
        comploctax[vertlocnum] = coarcomploctab[vepagsttax[vertlocnum] - coarvertlocbas];
    }
    else {
      memCpy (comploctax + baseval, vepagsttab, grafptr->vertlocnbr * sizeof (Gnum)); /* Query coarse vertices of local vertices */
      if (dgraphConnectedFetch (&coargrafdat, coarcomploctab - baseval, comploctax + baseval, grafptr->vertlocnbr, 0) != 0) {
        errorPrint ("dgraphConnected2: cannot prolong component indices");
        o = 1;
      }
    }
  }

  memFree    (coarcomploctab);
  dgraphExit (&coargrafdat);
  memFree    (vepagsttab);

  return (o);
}

/* This routine computes the connected components
** of the given distributed graph. Two neighbor
** vertices belong to the same component if the
** given part array is NULL, or if they have the
** same part value. Components are numbered from
** 0, in ascending order of the smallest global
** number of their vertices, so that the result
** is deterministic and does not depend on the
** number of processes and threads.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
dgraphConnected (
Dgraph * restrict const       grafptr,            /*+ Distributed graph to process                       +*/
const Gnum * restrict const   partloctax,         /*+ Based local part array, or NULL                    +*/
Gnum * restrict const         compglbptr,         /*+ Pointer to global number of components             +*/
Gnum * restrict const         comploctax,         /*+ Based array of component indices of local vertices +*/
Context * restrict const      contptr)            /*+ Execution context                                  +*/
{
  Gnum *              partgsttab;                 /* Part array, ghosts included [norestrict] */
  int                 cheklocval;
  int                 o;

  if (dgraphGhst (grafptr) != 0) {                /* Compute ghost edge array if not already present */
    errorPrint ("dgraphConnected: cannot compute ghost edge array");
    return (1);
  }

  partgsttab = NULL;
  if (partloctax != NULL) {                       /* If part array has to be extended to ghost vertices */
    cheklocval = 0;
    if ((partgsttab = memAlloc (grafptr->vertgstnbr * sizeof (Gnum))) == NULL) {
      errorPrint ("dgraphConnected: out of memory");
      cheklocval = 1;
    }
    if (dgraphConnectedCheck (grafptr, cheklocval) != 0) { /* Next collective is halo exchange */
      if (partgsttab != NULL)
        memFree (partgsttab);
      return (1);
    }

    memCpy (partgsttab, partloctax + grafptr->baseval, grafptr->vertlocnbr * sizeof (Gnum));
    if (dgraphHaloSync (grafptr, partgsttab, GNUM_MPI) != 0) {
      errorPrint ("dgraphConnected: cannot propagate part array");
      memFree    (partgsttab);
      return (1);
    }
  }

  o = dgraphConnected2 (grafptr, (partgsttab != NULL) ? (partgsttab - grafptr->baseval) : NULL,
                        DGRAPHCONNECTEDNONE, compglbptr, comploctax, contptr);

  if (partgsttab != NULL)
    memFree (partgsttab);

  return (o);
}
