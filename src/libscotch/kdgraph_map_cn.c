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
/**   NAME       : kdgraph_map_cn.c                        **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module reconnects the parts of a   **/
/**                distributed k-way mapping which are     **/
/**                made of several connected components,   **/
/**                by moving their smaller components to   **/
/**                neighbor parts. Load balance is not     **/
/**                enforced.                               **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 dec 2026     **/
/**                                 to   : 28 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This is the distributed counterpart   **/
/**                  of kgraphMapCn(). The connected       **/
/**                  components of the parts are           **/
/**                  computed by dgraphConnected(), and    **/
/**                  their quotient graph is centralized   **/
/**                  on all processes, which apply to it   **/
/**                  the same deterministic merging        **/
/**                  routine as kgraphMapCn().             **/
/**                  Since components and colors do not    **/
/**                  depend on the number of processes,    **/
/**                  the resulting mapping is the same     **/
/**                  whatever the distribution of the      **/
/**                  graph, for a given input mapping.     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#define SCOTCH_KDGRAPH_MAP_CN

#include "module.h"
#include "common.h"
#include "comm.h"
#include "context.h"
#include "parser.h"
#include "arch.h"
#include "graph.h"
#include "mapping.h"
#include "kgraph.h"
#include "kgraph_map_cn.h"
#include "dgraph.h"
#include "dgraph_connected.h"
#include "dgraph_quotient.h"
#include "dmapping.h"
#include "kdgraph.h"
#include "kdgraph_map_rb.h"
#include "kdgraph_map_cn.h"

/**********************************/
/*                                */
/* The error handling subroutine. */
/*                                */
/**********************************/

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

#ifdef SCOTCH_DEBUG_KDMAP2

static
int
kdgraphMapCnCheck (
const Dgraph * restrict const grafptr,
const int                     cheklocval)
{
  int                 chekglbval;

  if (MPI_Allreduce ((void *) &cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("kdgraphMapCnCheck: communication error");
    chekglbval = 1;
  }

  return (chekglbval);
}

#else /* SCOTCH_DEBUG_KDMAP2 */

#define kdgraphMapCnCheck(grafptr,cheklocval) (cheklocval)

#endif /* SCOTCH_DEBUG_KDMAP2 */

/***************************************/
/*                                     */
/* The component building subroutines. */
/*                                     */
/***************************************/

/* This routine computes the sorted array of
** the distinct terminal domain numbers which
** are used by the given local terminal array,
** across all processes. Their indices in this
** array are the "colors" of the parts. The
** terminal array is then replaced by the color
** array. The given error flag is shared with
** all processes, so that all give up when any
** of them failed before.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
kdgraphMapCnColor (
const Dgraph * restrict const grafptr,            /*+ Distributed graph                             +*/
Gnum * restrict const         colrloctab,         /*+ Terminal array, replaced by color array       +*/
Gnum * restrict const         sortloctab,         /*+ Work array of size vertlocnbr                 +*/
Gnum ** const                 colrglbptr,         /*+ Pointer to array of terminal numbers, to free +*/
Gnum * const                  colrnbrptr,         /*+ Pointer to number of colors                   +*/
const int                     cheklocval)         /*+ Error flag of caller                          +*/
{
  Gnum * restrict     colrglbtab;                 /* Sorted array of terminal numbers */
  Gnum                colrglbnbr;
  Gnum                colrlocnbr;
  Gnum                colrnum;
  Gnum * restrict     cntgtab;                    /* Array of (number of terminals, error flag) pairs */
  Cnum * restrict     dcnttab;                    /* Count array for terminal numbers                 */
  Cnum * restrict     ddsptab;                    /* Displacement array for terminal numbers          */
  Gnum                cntgloctab[2];
  Gnum                vertlocnum;
  int                 procnum;
  Gnum                sortnum;
  int                 chekglbval;

  const int           procglbnbr = grafptr->procglbnbr;
  const Gnum          vertlocnbr = grafptr->vertlocnbr;

  colrlocnbr = 0;
  if (cheklocval == 0) {                          /* Compute sorted local terminal numbers */
    memCpy (sortloctab, colrloctab, vertlocnbr * sizeof (Gnum));
    intSort1asc1 (sortloctab, vertlocnbr);

    for (sortnum = 0; sortnum < vertlocnbr; sortnum ++) {
      if ((colrlocnbr == 0) || (sortloctab[sortnum] != sortloctab[colrlocnbr - 1]))
        sortloctab[colrlocnbr ++] = sortloctab[sortnum];
    }
  }

  chekglbval = 0;
  if (memAllocGroup ((void **) (void *)
                     &cntgtab, (size_t) (procglbnbr * 2 * sizeof (Gnum)),
                     &dcnttab, (size_t) (procglbnbr * sizeof (Cnum)),
                     &ddsptab, (size_t) (procglbnbr * sizeof (Cnum)), NULL) == NULL) {
    errorPrint ("kdgraphMapCnColor: out of memory (1)");
    chekglbval = 1;
  }

  if (kdgraphMapCnCheck (grafptr, chekglbval) != 0) { /* Error flag of caller is carried by next collective, which needs receive array */
    if (cntgtab != NULL)
      memFree (cntgtab);
    return (1);
  }

  cntgloctab[0] = colrlocnbr;                     /* Share numbers of local terminals and error flags */
  cntgloctab[1] = (Gnum) cheklocval;
  if (MPI_Allgather (cntgloctab, 2, GNUM_MPI, cntgtab, 2, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("kdgraphMapCnColor: communication error (1)");
    memFree    (cntgtab);
    return (1);
  }
  for (procnum = 0, colrglbnbr = 0; procnum < procglbnbr; procnum ++) {
    if (cntgtab[2 * procnum + 1] != 0) {          /* If some process failed, give up */
      memFree (cntgtab);
      return  (1);
    }
    if ((colrglbnbr + cntgtab[2 * procnum]) > (Gnum) CNUMMAX) { /* Same test on all processes */
      errorPrint ("kdgraphMapCnColor: communication size out of bounds");
      memFree    (cntgtab);
      return (1);
    }
    dcnttab[procnum] = (Cnum) cntgtab[2 * procnum];
    ddsptab[procnum] = (Cnum) colrglbnbr;
    colrglbnbr += cntgtab[2 * procnum];
  }

  chekglbval = 0;
  if ((colrglbtab = memAlloc (colrglbnbr * sizeof (Gnum))) == NULL) {
    errorPrint ("kdgraphMapCnColor: out of memory (2)");
    chekglbval = 1;
  }
  if (kdgraphMapCnCheck (grafptr, chekglbval) != 0) { /* Next collective cannot carry the error flag */
    if (colrglbtab != NULL)
      memFree (colrglbtab);
    memFree (cntgtab);
    return  (1);
  }

  if (commAllgatherv (sortloctab, (Cnum) colrlocnbr, GNUM_MPI, colrglbtab, dcnttab, ddsptab, GNUM_MPI, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("kdgraphMapCnColor: communication error (2)");
    memFree    (colrglbtab);
    memFree    (cntgtab);
    return (1);
  }

  memFree (cntgtab);

  intSort1asc1 (colrglbtab, colrglbnbr);          /* Merge terminal numbers of all processes */
  for (sortnum = colrnum = 0; sortnum < colrglbnbr; sortnum ++) {
    if ((colrnum == 0) || (colrglbtab[sortnum] != colrglbtab[colrnum - 1]))
      colrglbtab[colrnum ++] = colrglbtab[sortnum];
  }
  colrglbnbr = colrnum;

  for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++) { /* Replace terminal numbers by colors */
    Gnum                colrmin;
    Gnum                colrmax;
    Gnum                termnum;

    termnum = colrloctab[vertlocnum];
    for (colrmin = 0, colrmax = colrglbnbr; (colrmax - colrmin) > 1; ) { /* Find color by dichotomy */
      Gnum                colrmed;

      colrmed = (colrmax + colrmin) / 2;
      if (colrglbtab[colrmed] <= termnum)
        colrmin = colrmed;
      else
        colrmax = colrmed;
    }
    colrloctab[vertlocnum] = colrmin;
  }

  *colrglbptr = colrglbtab;
  *colrnbrptr = colrglbnbr;

  return (0);
}

/* This routine replaces all the fragments of
** the given distributed mapping by a single
** fragment per process, which holds the local
** vertices of the given graph and the given
** colors of these vertices. Since fragments
** held by a process may hold vertices of other
** processes, it must be called by all processes.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
kdgraphMapCnRemap (
const Dgraph * restrict const grafptr,            /*+ Distributed graph              +*/
Dmapping * restrict const     mappptr,            /*+ Mapping to update              +*/
const Gnum * restrict const   colrloctab,         /*+ Color of local vertices        +*/
const Gnum * restrict const   colrglbtab,         /*+ Terminal number of every color +*/
Gnum * restrict const         sortloctab)         /*+ Work array of size vertlocnbr  +*/
{
  DmappingFrag * restrict fragptr;
  DmappingFrag *          fragtmp;
  Gnum                    domnnbr;
  Gnum                    domnnum;
  Gnum                    sortnum;
  Gnum                    vertlocnum;

  const Gnum          vertlocnbr = grafptr->vertlocnbr;

  memCpy (sortloctab, colrloctab, vertlocnbr * sizeof (Gnum)); /* Compute sorted local colors */
  intSort1asc1 (sortloctab, vertlocnbr);
  for (sortnum = domnnbr = 0; sortnum < vertlocnbr; sortnum ++) {
    if ((domnnbr == 0) || (sortloctab[sortnum] != sortloctab[domnnbr - 1]))
      sortloctab[domnnbr ++] = sortloctab[sortnum];
  }

  if ((fragptr = kdgraphMapRbAdd2 (vertlocnbr, (Anum) domnnbr)) == NULL) { /* Fragment arrays are freed separately by dmapExit() */
    errorPrint ("kdgraphMapCnRemap: cannot create fragment");
    return (1);
  }

  for (domnnum = 0; domnnum < domnnbr; domnnum ++) /* Domains of colors have been checked by caller */
    archDomTerm (&mappptr->archdat, &fragptr->domntab[domnnum], (ArchDomNum) colrglbtab[sortloctab[domnnum]]);

  for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++) { /* Set domain indices of local vertices */
    Gnum                domnmin;
    Gnum                domnmax;

    for (domnmin = 0, domnmax = domnnbr; (domnmax - domnmin) > 1; ) { /* Find domain index by dichotomy */
      Gnum                domnmed;

      domnmed = (domnmax + domnmin) / 2;
      if (sortloctab[domnmed] <= colrloctab[vertlocnum])
        domnmin = domnmed;
      else
        domnmax = domnmed;
    }
    fragptr->parttab[vertlocnum] = (Anum) domnmin;
  }

  if (grafptr->vnumloctax != NULL)                /* Set global numbers of local vertices */
    memCpy (fragptr->vnumtab, grafptr->vnumloctax + grafptr->baseval, vertlocnbr * sizeof (Gnum));
  else {
    const Gnum          vertlocadj = (Gnum) grafptr->procvrttab[grafptr->proclocnum];

    for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++)
      fragptr->vnumtab[vertlocnum] = vertlocadj + vertlocnum;
  }
  for (fragtmp = mappptr->fragptr; fragtmp != NULL; ) { /* Free old fragments, as done by dmapExit() */
    DmappingFrag *      fragnxt;

    fragnxt = fragtmp->nextptr;
    memFree (fragtmp->vnumtab);
    memFree (fragtmp->parttab);
    memFree (fragtmp->domntab);
    memFree (fragtmp);
    fragtmp = fragnxt;
  }
  mappptr->fragptr    = NULL;
  mappptr->fragnbr    = 0;
  mappptr->vertlocmax = 0;
  mappptr->vertlocnbr = 0;

  dmapAdd (mappptr, fragptr);

  return (0);
}

/*****************************/
/*                           */
/* This is the main routine. */
/*                           */
/*****************************/

/* This routine reconnects the parts of the given
** distributed mapping. If every part is connected,
** the mapping is left unchanged. Else, the quotient
** graph of the connected components of the parts
** is built and centralized on all processes, and
** the small components of every part are merged
** with their least loaded neighbor parts, by means
** of the same routine as for kgraphMapCn().
** It returns:
** - 0   : if the mapping could be computed.
** - !0  : on error.
*/

int
kdgraphMapCn (
Kdgraph * restrict const    grafptr,              /*+ Distributed graph +*/
Kdmapping * restrict const  mappptr)              /*+ Mapping to update +*/
{
  Dgraph              qdgrfdat;                   /* Distributed quotient graph of connected components of parts */
  Graph               qgrfdat;                    /* Centralized quotient graph                                  */
  Gnum *              colrloctab;                 /* Terminal, then color, then new color of local vertices      */
  Gnum *              sortloctab;                 /* Work array                                                  */
  Gnum *              compgsttab;                 /* Component of local vertices, ghosts included                */
  Gnum *              colrglbtab;                 /* Terminal number of every color                              */
  Gnum                colrglbnbr;
  Gnum *              qvcotab;                    /* Color of quotient vertices, plus error flag                 */
  Gnum *              qnewtab;                    /* New color of quotient vertices                              */
  Gnum *              colotab;                    /* Load of every color                                         */
  Gnum *              cploavg;                    /* Target average load of every color                          */
  Gnum                compglbnbr;
  Gnum                colrnum;
  Gnum                vertlocnum;
  double              domnwght;                   /* Weight of initial domain                                    */
  int                 cheklocval;
  int                 o;

  Dgraph * restrict const   dgrfptr = &grafptr->s;
  Dmapping * restrict const dmapptr = mappptr->mappptr;
  const Gnum                baseval = dgrfptr->baseval;

  if (archDomSize (&dmapptr->archdat, &grafptr->m.domnorg) <= 1) /* Nothing to reconnect with a single domain */
    return (0);

  if (dgraphGhst (dgrfptr) != 0) {                /* Compute ghost edge array if not already present */
    errorPrint ("kdgraphMapCn: cannot compute ghost edge array");
    return (1);
  }

  cheklocval = 0;
  if (memAllocGroup ((void **) (void *)
                     &colrloctab, (size_t) (dgrfptr->vertlocnbr * sizeof (Gnum)),
                     &sortloctab, (size_t) (dgrfptr->vertlocnbr * sizeof (Gnum)),
                     &compgsttab, (size_t) (dgrfptr->vertgstnbr * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("kdgraphMapCn: out of memory (1)");
    cheklocval = 1;
  }
  if (kdgraphMapCnCheck (dgrfptr, cheklocval) != 0) { /* Next collective is in dmapTerm(), which cannot carry the error flag */
    if (colrloctab != NULL)
      memFree (colrloctab);
    return (1);
  }

  if (dmapTerm (dmapptr, dgrfptr, colrloctab) != 0) { /* Get terminal numbers of local vertices */
    errorPrint ("kdgraphMapCn: cannot get terminal numbers");
    cheklocval = 1;
  }
  if (kdgraphMapCnColor (dgrfptr, colrloctab, sortloctab, &colrglbtab, &colrglbnbr, cheklocval) != 0) {
    errorPrint ("kdgraphMapCn: cannot compute colors");
    memFree    (colrloctab);                      /* Free group leader */
    return (1);
  }

  if (dgraphConnected (dgrfptr, colrloctab - baseval, &compglbnbr, compgsttab - baseval, grafptr->contptr) != 0) {
    errorPrint ("kdgraphMapCn: cannot compute part components");
    memFree    (colrglbtab);
    memFree    (colrloctab);
    return (1);
  }
  if (compglbnbr == colrglbnbr) {                 /* If every part is connected, nothing to do */
    memFree (colrglbtab);
    memFree (colrloctab);
    return  (0);
  }

  cheklocval = 0;
  if (memAllocGroup ((void **) (void *)
                     &qvcotab, (size_t) ((compglbnbr + 1) * sizeof (Gnum)),
                     &qnewtab, (size_t) (compglbnbr       * sizeof (Gnum)),
                     &colotab, (size_t) (colrglbnbr       * sizeof (Gnum)),
                     &cploavg, (size_t) (colrglbnbr       * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("kdgraphMapCn: out of memory (2)");
    cheklocval = 1;
  }
  if (kdgraphMapCnCheck (dgrfptr, cheklocval) != 0) { /* Error flag cannot be carried without reduction array */
    if (qvcotab != NULL)
      memFree (qvcotab);
    memFree (colrglbtab);
    memFree (colrloctab);
    return  (1);
  }

  domnwght = (double) archDomWght (&dmapptr->archdat, &grafptr->m.domnorg);
  for (colrnum = 0; colrnum < colrglbnbr; colrnum ++) { /* Compute target average loads of colors */
    ArchDom             domndat;

    if (archDomTerm (&dmapptr->archdat, &domndat, (ArchDomNum) colrglbtab[colrnum]) != 0) {
      errorPrint ("kdgraphMapCn: cannot set domain");
      cheklocval = 1;
      break;
    }
    cploavg[colrnum] = (Gnum) (((double) dgrfptr->veloglbsum * (double) archDomWght (&dmapptr->archdat, &domndat)) / domnwght);
  }

  memSet (qvcotab, ~0, compglbnbr * sizeof (Gnum)); /* Colors of quotient vertices are set by their local fine vertices */
  for (vertlocnum = 0; vertlocnum < dgrfptr->vertlocnbr; vertlocnum ++)
    qvcotab[compgsttab[vertlocnum]] = colrloctab[vertlocnum];
  qvcotab[compglbnbr] = (Gnum) cheklocval;        /* Carry error flag */
  if (MPI_Allreduce (MPI_IN_PLACE, qvcotab, compglbnbr + 1, GNUM_MPI, MPI_MAX, dgrfptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("kdgraphMapCn: communication error");
    qvcotab[compglbnbr] = 1;
  }
  if (qvcotab[compglbnbr] != 0) {
    memFree (qvcotab);                            /* Free group leader */
    memFree (colrglbtab);
    memFree (colrloctab);
    return  (1);
  }

  for (vertlocnum = 0; vertlocnum < dgrfptr->vertlocnbr; vertlocnum ++) /* Build based fine-to-coarse array for quotient graph */
    compgsttab[vertlocnum] += baseval;

  dgraphInit (&qdgrfdat, dgrfptr->proccomm);
  if (dgraphQuotient (dgrfptr, &qdgrfdat, compgsttab, compglbnbr, grafptr->contptr) != 0) {
    errorPrint ("kdgraphMapCn: cannot build quotient graph");
fail:
    dgraphExit (&qdgrfdat);
    memFree    (qvcotab);                         /* Free group leader */
    memFree    (colrglbtab);
    memFree    (colrloctab);
    return (1);
  }
  if (dgraphGatherAll (&qdgrfdat, &qgrfdat) != 0) {
    errorPrint ("kdgraphMapCn: cannot centralize quotient graph");
    goto fail;
  }

  if (kgraphMapCnMerge (&qgrfdat, qvcotab - baseval, NULL, qnewtab - baseval, colotab, /* Same result on all processes */
                        cploavg, (Anum) colrglbnbr, grafptr->contptr) != 0) {
    errorPrint ("kdgraphMapCn: cannot merge components");
    graphExit  (&qgrfdat);
    goto fail;
  }
  graphExit (&qgrfdat);

  for (vertlocnum = 0; vertlocnum < dgrfptr->vertlocnbr; vertlocnum ++) { /* Apply new colors to local vertices */
    Gnum                colrval;

    colrval = qnewtab[compgsttab[vertlocnum] - baseval];
    if (colrval >= 0)                             /* If quotient vertex was reached, it may have changed color */
      colrloctab[vertlocnum] = colrval;
  }

  o = kdgraphMapCnRemap (dgrfptr, dmapptr, colrloctab, colrglbtab, sortloctab); /* Replace mapping fragments on all processes */

  dgraphExit (&qdgrfdat);
  memFree    (qvcotab);                           /* Free group leader */
  memFree    (colrglbtab);
  memFree    (colrloctab);

  return (o);
}
