/* Copyright 2025,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : graph_quotient.c                        **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module contains the source graph   **/
/**                quotient functions.                     **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 24 jan 2025     **/
/**                                 to   : 29 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This code greatly derives from that   **/
/**                  in "graph_coarsen.c".                 **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#define SCOTCH_GRAPH_QUOTIENT

#include "module.h"
#include "common.h"
#include "context.h"
#include "arch.h"
#include "graph.h"
#include "graph_quotient_edge.h"
#include "graph_quotient.h"

/*****************************************/
/*                                       */
/* The edge hash table resizing routine. */
/*                                       */
/*****************************************/

static
int
graphQuotientHashResize (
GraphQuotientHash * restrict *  hashtabptr,
Gnum * const                    hashmaxptr,
Gnum * const                    hashmskptr,
Gnum                            coarvertnum)
{
  GraphQuotientHash * restrict  hashtab;
  Gnum                          hashold;          /* Size of old hash table (half of new) */
  Gnum                          hashsiz;
  Gnum                          hashmax;
  Gnum                          hashmsk;
  Gnum                          hashbas;
  Gnum                          hashnnd;

  hashmax = *hashmaxptr << 1;                     /* Compute new sizes */
  hashold = *hashmaxptr << 2;
  hashsiz = *hashmaxptr << 3;
  hashmsk = hashsiz - 1;

  if ((hashtab = memRealloc ((void*) *hashtabptr, (size_t) (hashsiz * sizeof (GraphQuotientHash)))) == NULL) {
    errorPrint ("graphQuotientHashResize: out of memory");
    return (1);
  }
  *hashtabptr = hashtab;                          /* Old table no longer exists, even if an error occurs below */

  memSet (hashtab + hashold, ~0, hashold * sizeof (GraphQuotientHash));

  for (hashbas = hashold - 1; hashtab[hashbas].coarvertnum == coarvertnum; hashbas --) ; /* Start index of first segment to reconsider is last empty slot */

  hashnnd = hashold;                              /* First segment to reconsider ends at the end of the old array */

  while (hashnnd != hashbas) {                    /* For each of the two segments to consider */
    Gnum                hashnum;

    for (hashnum = hashbas; hashnum < hashnnd; hashnum ++) { /* Re-compute position of vertices in new table */
      if (hashtab[hashnum].coarvertnum == coarvertnum) { /* If hash slot used in this pass                   */
        Gnum                coarvertend;
        Gnum                hashnew;

        coarvertend = hashtab[hashnum].coarvertend;
        for (hashnew = (coarvertend * GRAPHQUOTIENTHASHPRIME) & hashmsk; ; hashnew = (hashnew + 1) & hashmsk) {
          if (hashnew == hashnum)                 /* If hash slot is the same        */
            break;                                /* There is nothing to do          */
          if (hashtab[hashnew].coarvertnum != coarvertnum) { /* If new slot is empty */
#ifdef SCOTCH_DEBUG_GRAPH2
            if ((hashnew > hashnum) && (hashnew < hashnnd)) { /* If vertex is not moved either before its old position or after the end of the segment */
              errorPrint ("graphQuotientHashResize: internal error");
              return (1);
            }
#endif /* SCOTCH_DEBUG_GRAPH2 */
            hashtab[hashnew] = hashtab[hashnum];  /* Copy data to new slot */
            hashtab[hashnum].coarvertnum = ~0;    /* Make old slot empty   */
            break;
          }
        }
      }
    }
    hashnnd = hashbas;                            /* End of second segment to consider is start of first one    */
    hashbas = 0;                                  /* Start of second segment is beginning of array              */
  }                                               /* After second segment, hashsta = hashend = 0 and loop stops */

  *hashmaxptr = hashmax;
  *hashmskptr = hashmsk;

  return (0);
}

/****************************************/
/*                                      */
/* The edge array building subroutines. */
/*                                      */
/****************************************/

#define GRAPHQUOTIENTDATA           GraphQuotientData
#define GRAPHQUOTIENTTHREAD         GraphQuotientThread
#define GRAPHQUOTIENTITERDECL                                           \
  Gnum                coarhashmax;                                      \
  Gnum                coarhashmsk;                                      \
  Gnum                coarhashnbr;                                      \
  const Gnum * restrict const       finecoartax = coarptr->finecoartax; \
  const Gnum * const                frsttax = coarptr->frsttax;         \
  const Gnum * const                nexttax = coarptr->nexttax;
#define GRAPHQUOTIENTITERINIT                                                              \
    coarhashmax = thrdptr->coarhashmax;                                                    \
    coarhashmsk = thrdptr->coarhashsiz - 1;                                                \
    coarhashnbr = 0;                                /* Start from scratch in hash table */ \
    finevertnum = frsttax[coarvertnum];             /* Coarse vertices are never empty */  \
    do {
#define GRAPHQUOTIENTITERHADD                                                                                        \
              coarhashnbr ++;                                                                                        \
              if (coarhashnbr > coarhashmax) {    /* Table should not be filled-in to capacity */                    \
                if (graphQuotientHashResize (&thrdptr->coarhashtab, &coarhashmax, &coarhashmsk, coarvertnum) != 0) { \
                  errorPrint (STRINGIFY (GRAPHQUOTIENTEDGENAME) ": cannot resize hash table");                       \
                  return (1);                                                                                        \
                }                                                                                                    \
                coarhashtab = thrdptr->coarhashtab;                                                                  \
              }
#define GRAPHQUOTIENTITERNEXT                                                          \
      finevertnum = nexttax[finevertnum];         /* Get next fine vertex           */ \
    } while (finevertnum != ~0);                  /* Skip to next quotiented vertex */

#define GRAPHQUOTIENTEDGENAME        graphQuotientEdgeLl
#define GRAPHQUOTIENTEDLOTAB
#include "graph_quotient_edge.c"
#undef GRAPHQUOTIENTEDGENAME
#undef GRAPHQUOTIENTEDLOTAB

#define GRAPHQUOTIENTEDGENAME        graphQuotientEdgeLu
#include "graph_quotient_edge.c"
#undef GRAPHQUOTIENTEDGENAME

#ifndef GRAPHQUOTIENTNOTHREAD                     /* Only relevant when threads are enabled */
#define GRAPHQUOTIENTEDGENAME        graphQuotientEdgeCt
#define GRAPHQUOTIENTEDGECOUNT                    /* Local coarse edge count routine */
#include "graph_quotient_edge.c"
#undef GRAPHQUOTIENTEDGENAME
#undef GRAPHQUOTIENTEDGECOUNT
#endif /* GRAPHQUOTIENTNOTHREAD */

/*****************************/
/*                           */
/* The quotienting routines. */
/*                           */
/*****************************/

#ifndef GRAPHQUOTIENTNOTHREAD

/* This routine aggregates a sum and max
** reduction of partial coarse graph
** parameters computed by multiple
** threads.
*/

static
void
graphQuotientReduce (
GraphQuotientThread * restrict const tlocptr,     /* Pointer to local thread block  */
GraphQuotientThread * restrict const tremptr,     /* Pointer to remote thread block */
const void * const                   globptr)     /* Unused                         */
{
  (void) globptr;                                 /* No global data needed */

  tlocptr->coaredgebas += tremptr->coaredgebas;   /* Sum number of local edges      */
  tlocptr->coaredloadj += tremptr->coaredloadj;   /* Sum edge load sum adjustments  */
  if (tremptr->coardegrmax > tlocptr->coardegrmax) /* Take maximum of degrees       */
    tlocptr->coardegrmax = tremptr->coardegrmax;
}

/* This routine performs a prefix scan
** sum operation on a single Gnum value,
** backed by a temporary area.
*/

static
void
graphQuotientScan (
Gnum * restrict const       tlocptr,              /* Pointer to local area   */
Gnum * restrict const       tremptr,              /* Pointer to remote area  */
const int                   srcpval,              /* Source phase value      */
const int                   dstpval,              /* Destination phase value */
const void * const          globptr)              /* Unused                  */
{
  (void) globptr;                                 /* No global data needed */

  tlocptr[dstpval] = tlocptr[srcpval] + ((tremptr == NULL) ? 0 : tremptr[srcpval]);
}
#endif /* GRAPHQUOTIENTNOTHREAD */

/* This routine is the threaded core of the building
** of the quotient graph from the fine graph.
** Its phases, separated by barriers, are:
** - 0 : allocation of the coarse graph by thread 0;
** - 1 : building of the lists of fine vertices of
**       every coarse vertex, and allocation of the
**       local hash tables;
** - 2 : count of coarse edges, closed by a scan;
** - 3 : building of coarse edges, closed by a
**       reduction;
** - 4 : sorting of coarse edges, in deterministic
**       mode.
** On error, a thread sets the error slot of its
** current phase, GRAPHQUOTIENTERRORSLOT (phase),
** and all threads test it after the barrier that
** closes this phase.
** When GRAPHQUOTIENTNOTHREAD is set, this routine
** is launched on thread 0 only, whatever the
** number of threads of the context, so that no
** barrier is ever performed.
** It returns:
** - void  : in all cases.
*/

static
void
graphQuotient3 (
ThreadDescriptor * restrict const   descptr,
GraphQuotientData * restrict const  coarptr)
{
  Gnum *              frsttax;                    /* [norestrict]                       */
  Gnum *              nexttax;                    /* [norestrict]                       */
  Gnum                coarhashsiz;
  Gnum                coarvertnbr;
  Gnum                coaredgebas;                /* Start of local edge sub-array      */
  Gnum                finevertnum;
  Gnum                finevertnnd;
  Gnum                coarvertfil;                /* Coarse vertices reached first      */
  Gnum                deteval;                    /* Flag set if deterministic behavior */

#ifndef GRAPHQUOTIENTNOTHREAD
  const int                             thrdnbr     = threadNbr (descptr);
#endif /* GRAPHQUOTIENTNOTHREAD */
  const int                             thrdnum     = threadNum (descptr); /* Always 0 when routine is run on thread 0 only */
  GraphQuotientThread * const           thrdptr     = &coarptr->thrdtab[thrdnum];
  const Graph * restrict const          finegrafptr = coarptr->finegrafptr;
  const Gnum * const                    finecoartax = coarptr->finecoartax; /* [norestrict] */
  Graph * const                         coargrafptr = coarptr->coargrafptr; /* [norestrict] */
  const Gnum                            baseval     = finegrafptr->baseval;

  coarvertnbr = coarptr->coarvertnbr;             /* Get provided number of vertices */

#ifndef GRAPHQUOTIENTNOTHREAD
  thrdptr->finevertbas = baseval + DATASCAN (finegrafptr->vertnbr, thrdnbr, thrdnum);
  thrdptr->finevertnnd = baseval + DATASCAN (finegrafptr->vertnbr, thrdnbr, thrdnum + 1);
#else /* GRAPHQUOTIENTNOTHREAD */
  thrdptr->finevertbas = baseval;                 /* Thread 0 takes care of all vertices */
  thrdptr->finevertnnd = finegrafptr->vertnnd;
#endif /* GRAPHQUOTIENTNOTHREAD */

#ifndef GRAPHQUOTIENTNOTHREAD
  if (thrdnum == 0)                               /* Thread 0 populates the graph data structure */
#endif /* GRAPHQUOTIENTNOTHREAD */
  {
    Gnum *              frsttab;
    Gnum *              nexttab;
    Gnum                coarvendsiz;

    coarvendsiz = ((coarptr->flagval & GRAPHQUOTIENTNOCOMPACT) != 0) ? coarvertnbr : 1; /* TRICK: If not a compact graph, allocate a whole array for vendtab */

    memSet (coargrafptr, 0, sizeof (Graph));      /* Initialize coarse graph on thread 0 */
    coargrafptr->flagval = GRAPHFREEVERT | GRAPHVERTGROUP | GRAPHFREEEDGE;
    coargrafptr->baseval = baseval;
    coargrafptr->vertnbr = coarvertnbr;
    coargrafptr->vertnnd = coarvertnbr + baseval;
    coargrafptr->velosum = finegrafptr->velosum;  /* Keep load of finer graph         */
    if ((memAllocGroup ((void **) (void *)        /* Allocate coarser graph structure */
                        &coargrafptr->verttax, (size_t) (coarvertnbr * sizeof (Gnum)),
                        &coargrafptr->vendtax, (size_t) (coarvendsiz * sizeof (Gnum)),
                        &coargrafptr->velotax, (size_t) (coarvertnbr * sizeof (Gnum)),
                        &frsttab,              (size_t) (coarvertnbr * sizeof (Gnum)),
                        &nexttab,              (size_t) (finegrafptr->vertnbr * sizeof (Gnum)), NULL) == NULL) ||
        ((coargrafptr->edgetax = memAlloc (finegrafptr->edgenbr * 2 * sizeof (Gnum))) == NULL)) { /* "* 2" for edlotab */
      errorPrint ("graphQuotient3: out of memory (1)");
      if (coargrafptr->verttax != NULL)
        memFree (coargrafptr->verttax);
      memSet (coargrafptr, 0, sizeof (Graph));    /* Nothing to free any longer     */
      coarptr->retutab[GRAPHQUOTIENTERRORSLOT (0)] = 1; /* Written by thread 0 only */
    }
    else {
      coargrafptr->verttax -= baseval;            /* Base coarse graph arrays */
      coargrafptr->vendtax  = ((coarptr->flagval & GRAPHQUOTIENTNOCOMPACT) != 0) ? (coargrafptr->vendtax - baseval) : (coargrafptr->verttax + 1);
      coargrafptr->velotax -= baseval;
      coargrafptr->edgetax -= baseval;
      coargrafptr->edlotax  = coargrafptr->edgetax + finegrafptr->edgenbr;

      memSet (frsttab, ~0, coarvertnbr * sizeof (Gnum));
      coarptr->frsttax = frsttab - baseval;
      coarptr->nexttax = nexttab - baseval;
    }
  }

#ifndef GRAPHQUOTIENTNOTHREAD
  if (thrdnbr > 1)
    threadBarrier (descptr);                      /* Ensure frsttax and nexttax has been allocated */
#endif /* GRAPHQUOTIENTNOTHREAD */
  if (coarptr->retutab[GRAPHQUOTIENTERRORSLOT (0)] != 0) /* After barrier, in case memory allocation failed */
    return;                                       /* All threads give up                                    */

  frsttax = coarptr->frsttax;
  nexttax = coarptr->nexttax;
  for (finevertnum = thrdptr->finevertbas, finevertnnd = thrdptr->finevertnnd, coarvertfil = 0;
       finevertnum < finevertnnd; finevertnum ++) {
    Gnum                coarvertnum;              /* Number of current coarse vertex */

    coarvertnum = finecoartax[finevertnum];       /* Get coarse vertex number */
#ifndef GRAPHQUOTIENTNOTHREAD
    if (thrdnbr > 1)                              /* If more than one thread */
      nexttax[finevertnum] = __sync_lock_test_and_set (&frsttax[coarvertnum], finevertnum);
    else
#endif /* GRAPHQUOTIENTNOTHREAD */
    {
      nexttax[finevertnum] = frsttax[coarvertnum];
      frsttax[coarvertnum] = finevertnum;
    }
    if (nexttax[finevertnum] == ~0)               /* If first fine vertex of its coarse vertex */
      coarvertfil ++;
  }
  thrdptr->coarvertfil = coarvertfil;

#ifndef GRAPHQUOTIENTNOTHREAD
  threadBarrier (descptr);

  if (thrdnbr > 1) {                              /* Sum counts of all threads */
    int                 thrdtmp;

    for (thrdtmp = 0, coarvertfil = 0; thrdtmp < thrdnbr; thrdtmp ++)
      coarvertfil += coarptr->thrdtab[thrdtmp].coarvertfil;
  }
#endif /* GRAPHQUOTIENTNOTHREAD */
  if (coarvertfil != coarvertnbr) {               /* If some coarse vertex is empty: user error, checked in all builds */
#ifndef GRAPHQUOTIENTNOTHREAD
    if (thrdnum == 0)                             /* Only thread 0 reports the error */
#endif /* GRAPHQUOTIENTNOTHREAD */
    {
      Gnum                coarvertnum;

      for (coarvertnum = baseval; frsttax[coarvertnum] != ~0; coarvertnum ++) ;
      errorPrint ("graphQuotient3: empty coarse vertex (" GNUMSTRING ")", coarvertnum);
      coarptr->retutab[GRAPHQUOTIENTERRORSLOT (1)] = 1;
    }
    return;                                       /* All threads give up, as they all saw the same sum */
  }

#ifdef SCOTCH_DEBUG_GRAPH3
  Gnum                coarvertnum;
  Gnum                finevertnbr;

  finevertnbr = 0;
  for (coarvertnum = baseval; coarvertnum < (coarvertnbr + baseval); coarvertnum ++) {
    Gnum                finevertnum;

    finevertnum = frsttax[coarvertnum];
    if (finevertnum == ~0) {                      /* Coarse vertices must never be empty */
      errorPrint ("graphQuotient3: internal error (1)");
      coarptr->retutab[GRAPHQUOTIENTERRORSLOT (1)] = 1;
      return;
    }
    do {
      finevertnbr ++;
      finevertnum = nexttax[finevertnum];
    } while (finevertnum != ~0);
  }
  if (finevertnbr != finegrafptr->vertnbr) {
    errorPrint ("graphQuotient3: internal error (2)");
    coarptr->retutab[GRAPHQUOTIENTERRORSLOT (1)] = 1; /* No problem if concurrent writes */
    return;
  }
#endif /* SCOTCH_DEBUG_GRAPH3 */

  coarhashsiz = coarptr->coarhashsiz;
  if ((thrdptr->coarhashtab = memAlloc (coarhashsiz * sizeof (GraphQuotientHash))) == NULL) { /* Allocate local hash table */
    errorPrint ("graphQuotient3: out of memory (2)");
    coarptr->retutab[GRAPHQUOTIENTERRORSLOT (1)] = 1;
  }
  else
    memSet (thrdptr->coarhashtab, ~0, coarhashsiz * sizeof (GraphQuotientHash)); /* Initialize local hash table */

  thrdptr->coarhashsiz = coarhashsiz;
  thrdptr->coarhashmax = coarhashsiz >> 2;        /* Use hash table at 1/4 of its capacity */

#ifndef GRAPHQUOTIENTNOTHREAD
  if (thrdnbr > 1) {                              /* If more than one thread                            */
    threadBarrier (descptr);                      /* Ensure all of nexttax and frsttax has been written */
    if (coarptr->retutab[GRAPHQUOTIENTERRORSLOT (1)] != 0) /* In case memory allocation failed          */
      goto fail;

    thrdptr->coarvertbas = baseval + DATASCAN (coarvertnbr, thrdnbr, thrdnum); /* Set bounds for coarse vertex processing */
    thrdptr->coarvertnnd = baseval + DATASCAN (coarvertnbr, thrdnbr, thrdnum + 1);

    if ((coarptr->flagval & GRAPHQUOTIENTNOCOMPACT) != 0) { /* If willing to have faster a non-compact graph */
      Gnum                coarvertnnd;
      Gnum                coarvertnum;
      Gnum                coaredgenbr;

      const Gnum * restrict const fineverttax = finegrafptr->verttax;
      const Gnum * restrict const finevendtax = finegrafptr->vendtax;

      for (coarvertnum = thrdptr->coarvertbas,    /* For all local coarse vertices */
           coarvertnnd = thrdptr->coarvertnnd, coaredgenbr = 0;
           coarvertnum < coarvertnnd; coarvertnum ++) {
        Gnum                finevertnum;

        finevertnum = frsttax[coarvertnum];
        do {                                      /* For all fine edges of multinode vertices */
          coaredgenbr += finevendtax[finevertnum] - fineverttax[finevertnum];
          finevertnum  = nexttax[finevertnum];
        } while (finevertnum != ~0);
      }
      thrdptr->coaredgebas = coaredgenbr;         /* Save upper bound on local number of coarse edges for scan */
    }
    else {
      thrdptr->coaredgebas = 0;                   /* No coarse edges accounted for yet                                        */
      if (graphQuotientEdgeCt (coarptr, thrdptr) != 0) /* Count number of coarse local edges in thrdptr->coaredgebas          */
        coarptr->retutab[GRAPHQUOTIENTERRORSLOT (2)] = 1; /* No problem if concurrent writes                                  */
      memSet (thrdptr->coarhashtab, ~0, thrdptr->coarhashsiz * sizeof (GraphQuotientHash)); /* Re-initialize local hash table */
    }
    thrdptr->scantab[0] = thrdptr->coaredgebas;
    threadScan (descptr, &thrdptr->scantab[0], sizeof (GraphQuotientThread), (ThreadScanFunc) graphQuotientScan, NULL); /* Compute scan on coarse edge indices */
    if (coarptr->retutab[GRAPHQUOTIENTERRORSLOT (2)] != 0) /* In case hash table resizing failed */
      goto fail;

#ifdef SCOTCH_DEBUG_GRAPH2
    if (thrdptr->scantab[0] > finegrafptr->edgenbr) {
      errorPrint ("graphQuotient3: internal error (3)");
      coarptr->retutab[GRAPHQUOTIENTERRORSLOT (3)] = 1;
      goto fail;
    }
    if (((coarptr->flagval & GRAPHQUOTIENTNOCOMPACT) != 0) &&
        (thrdnum == (thrdnbr - 1)) &&
        (thrdptr->scantab[0] != finegrafptr->edgenbr)) {
      errorPrint ("graphQuotient3: internal error (4)");
      coarptr->retutab[GRAPHQUOTIENTERRORSLOT (3)] = 1;
      goto fail;
    }
#endif /* SCOTCH_DEBUG_GRAPH2 */
    thrdptr->coaredgebas = thrdptr->scantab[0] - thrdptr->coaredgebas + baseval; /* Adjust value to have real edge start index */
  }
  else
#endif /* GRAPHQUOTIENTNOTHREAD */
  {
    if (coarptr->retutab[GRAPHQUOTIENTERRORSLOT (1)] != 0) /* If memory allocation failed */
      goto fail;

    thrdptr->coarvertbas =                        /* Set bounds for coarse vertex processing */
    thrdptr->coaredgebas = baseval;               /* Start from the beginning                */
    thrdptr->coarvertnnd = coarvertnbr + baseval;
  }

  coaredgebas = thrdptr->coaredgebas;             /* Record edge start index */
  if (((finegrafptr->edlotax != NULL) ? graphQuotientEdgeLl : graphQuotientEdgeLu) (coarptr, thrdptr) != 0) /* Build coarse graph edge array */
    coarptr->retutab[GRAPHQUOTIENTERRORSLOT (3)] = 1;

  memFree (thrdptr->coarhashtab);                 /* Free local hash table in all cases */

  thrdptr->coaredgebas -= coaredgebas;            /* Compute accurate number of local edges */

#ifndef GRAPHQUOTIENTNOTHREAD
  if (thrdnbr > 1)
    threadReduce (descptr, thrdptr, sizeof (GraphQuotientThread), (ThreadReduceFunc) graphQuotientReduce, 0, NULL); /* Sum edloadj and get maximum of degrmax */
#endif /* GRAPHQUOTIENTNOTHREAD */
  if (coarptr->retutab[GRAPHQUOTIENTERRORSLOT (3)] != 0) /* In case hash table resizing failed */
    return;

#ifndef GRAPHQUOTIENTNOTHREAD
  if (thrdnum == 0)
#endif /* GRAPHQUOTIENTNOTHREAD */
  {
    coargrafptr->edgenbr = thrdptr->coaredgebas;
    coargrafptr->edlosum = thrdptr->coaredloadj + finegrafptr->edlosum;
    coargrafptr->degrmax = thrdptr->coardegrmax;
#ifndef GRAPHQUOTIENTNOTHREAD
    if ((coarptr->flagval & GRAPHQUOTIENTNOCOMPACT) == 0) /* If graph is compact */
#endif /* GRAPHQUOTIENTNOTHREAD */
    {
      size_t              coaredlooft;
      byte *              coaredgetab;

      coargrafptr->verttax[coargrafptr->vertnnd] = coargrafptr->edgenbr + finegrafptr->baseval; /* Mark end of edge array */

      coaredlooft = (byte *) coargrafptr->edlotax - (byte *) coargrafptr->edgetax;
      if ((coaredgetab = memRealloc (coargrafptr->edgetax + baseval, coaredlooft + (coargrafptr->edgenbr * sizeof (Gnum)))) != NULL) { /* If shrinking failed, keep larger array */
        coargrafptr->edgetax = (Gnum *) coaredgetab - baseval;
        coargrafptr->edlotax = (Gnum *) (coaredgetab + coaredlooft) - baseval;
      }
    }
    coargrafptr->edgesiz = (coarvertnbr > 0)      /* Works for compact and non-compact graphs */
                           ? (coargrafptr->vendtax[coargrafptr->vertnnd - 1] - baseval) : 0;
  }

  contextValuesGetInt (coarptr->contptr, CONTEXTOPTIONNUMDETERMINISTIC, &deteval);
  if (deteval == 1) {                             /* Sort edgetax and edlotax if deterministic */
    Gnum                    coarvertnum;
    Gnum                    coarvertnnd;
    Gnum *                  edlosorttab;
    Gnum                    sortnum;
    GraphQuotientEdgeSort * sorttab;

#ifndef GRAPHQUOTIENTNOTHREAD
    threadBarrier (descptr);                      /* Ensure all coarse graph data has been written by thread 0 */
#endif /* GRAPHQUOTIENTNOTHREAD */

    if (memAllocGroup ((void **) (void *)
                       &sorttab,     (size_t) (coargrafptr->degrmax * sizeof (GraphQuotientEdgeSort)),
                       &edlosorttab, (size_t) (coargrafptr->degrmax * sizeof (Gnum)), NULL) == NULL) {
      errorPrint ("graphQuotient3: out of memory (3)");
      coarptr->retutab[GRAPHQUOTIENTERRORSLOT (4)] = 1;
      return;
    }

    for (coarvertnum = thrdptr->coarvertbas,
         coarvertnnd = thrdptr->coarvertnnd;
         coarvertnum < coarvertnnd; coarvertnum ++) {
      Gnum                coaredgenum;
      Gnum                coardegrval;

      coaredgenum = coargrafptr->verttax[coarvertnum];
      coardegrval = coargrafptr->vendtax[coarvertnum] - coargrafptr->verttax[coarvertnum];
      for (sortnum = 0; sortnum < coardegrval; sortnum ++) {
        sorttab[sortnum].vertend = coargrafptr->edgetax[coaredgenum + sortnum];
        sorttab[sortnum].edgenum = coaredgenum + sortnum;
      }

      intSort2asc1(sorttab, coardegrval);

      for (sortnum = 0; sortnum < coardegrval; sortnum ++) {
        coargrafptr->edgetax[coaredgenum + sortnum] = sorttab[sortnum].vertend;
        edlosorttab[sortnum] = coargrafptr->edlotax[sorttab[sortnum].edgenum];
      }
      memCpy(coargrafptr->edlotax + coaredgenum, edlosorttab, coardegrval * sizeof (Gnum));
    }

    memFree (sorttab);                            /* Free group leader */
  }
  return;                                         /* Skip error handling */

fail:
  if (thrdptr->coarhashtab != NULL)               /* Free local hash table if it was allocated */
    memFree (thrdptr->coarhashtab);
}

/* This routine is the sequential core of the
** quotient graph building process.
** It returns:
** - 0  : if the graph has been coarsened.
** - 1  : if the graph could not be coarsened.
** - 2  : on error.
*/

static
int
graphQuotient2 (
GraphQuotientData * restrict const  coarptr)
{
  Gnum                coarhashsiz;

  const Graph * restrict const      finegrafptr = coarptr->finegrafptr;
#ifndef GRAPHQUOTIENTNOTHREAD
  const int                         thrdnbr     = contextThreadNbr (coarptr->contptr);
#else /* GRAPHQUOTIENTNOTHREAD */
  const int                         thrdnbr     = 1; /* Only thread 0 will run graphQuotient3() */
#endif /* GRAPHQUOTIENTNOTHREAD */

  for (coarhashsiz = 32; coarhashsiz < finegrafptr->degrmax; coarhashsiz <<= 1) ; /* Compute size of hash table */
  coarptr->coarhashsiz = coarhashsiz;             /* Record it for subsequent local hash table allocation       */

#ifndef GRAPHQUOTIENTNOTHREAD
  if (thrdnbr <= 1)                               /* If no multithreading, coarse graph will always be compact */
#endif /* GRAPHQUOTIENTNOTHREAD */
    coarptr->flagval &= ~GRAPHQUOTIENTNOCOMPACT;  /* Non-compact graphs always imply more than one thread */

  if ((coarptr->thrdtab = memAlloc (thrdnbr * sizeof (GraphQuotientThread))) == NULL) {
    errorPrint ("graphQuotient2: out of memory");
    return (1);
  }
  coarptr->retutab[0] =                           /* Assume no error */
  coarptr->retutab[1] = 0;

#ifndef GRAPHQUOTIENTNOTHREAD
  contextThreadLaunch (coarptr->contptr, (ThreadFunc) graphQuotient3, (void *) coarptr);
#else /* GRAPHQUOTIENTNOTHREAD */
  contextThreadLaunchSingle (coarptr->contptr, (ThreadFunc) graphQuotient3, (void *) coarptr);
#endif /* GRAPHQUOTIENTNOTHREAD */

  memFree (coarptr->thrdtab);

  if ((coarptr->retutab[0] | coarptr->retutab[1]) != 0) { /* If coarse graph could not be built */
    graphFree (coarptr->coargrafptr);             /* Free partly built coarse graph             */
    return (1);
  }

#ifdef SCOTCH_DEBUG_GRAPH2
  if (graphCheck (coarptr->coargrafptr) != 0) {   /* Check graph consistency */
    errorPrint ("graphQuotient2: inconsistent graph data");
    graphFree  (coarptr->coargrafptr);
    return (1);
  }
#endif /* SCOTCH_DEBUG_GRAPH2 */

  return (0);
}

/* This routine builds a quotient graph from the fine
** graph topology and a user-provided fine to quotient
** array.
** It returns:
** - 0  : if the graph has been coarsened.
** - 1  : on error.
*/

int
graphQuotient (
const Graph * restrict const  finegrafptr,        /*+ Graph to coarsen                                       +*/
Graph * restrict const        coargrafptr,        /*+ Quotient graph to build                                +*/
const Gnum * restrict const   finecoartab,        /*+ Pointer to un-based user-provided fine-to-coarse array +*/
const Gnum                    coarvertnbr,        /*+ User-provided number of coarse vertices                +*/
Context * restrict const      contptr)
{
  GraphQuotientData   quotdat;
  INT                 memoval;                    /* Flag for memory saving */
#ifdef SCOTCH_DEBUG_GRAPH2
  Gnum                finevertnum;

  if (coarvertnbr < 0) {
    errorPrint ("graphQuotient: invalid parameters (1)");
    return (1);
  }

  for (finevertnum = 0; finevertnum < finegrafptr->vertnbr; finevertnum ++) {
    Gnum                coarvertnum;

    coarvertnum = finecoartab[finevertnum];
    if ((coarvertnum < finegrafptr->baseval) ||
        (coarvertnum >= (finegrafptr->baseval + coarvertnbr))) {
      errorPrint ("graphQuotient: invalid parameters (2)"); /* Invalid coarse vertex number */
      return (1);
    }
  }                                               /* Empty coarse vertices are checked by graphQuotient3() in all builds */
#endif /* SCOTCH_DEBUG_GRAPH2 */

  contextValuesGetInt (contptr, CONTEXTOPTIONNUMMEMORY, &memoval); /* Get memory option flag                                               */
  quotdat.flagval     = (memoval != 0) ? GRAPHQUOTIENTNONE : GRAPHQUOTIENTNOCOMPACT; /* If willing to save memory, request a compact graph */
  quotdat.finegrafptr = finegrafptr;
  quotdat.finecoartax = finecoartab - finegrafptr->baseval;
  quotdat.coarvertnbr = coarvertnbr;
  quotdat.coargrafptr = coargrafptr;
  quotdat.contptr     = contptr;

  return (graphQuotient2 (&quotdat));
}
