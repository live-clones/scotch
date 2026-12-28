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
/**   NAME       : dgraph_quotient.c                       **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This file implements the distributed    **/
/**                quotienting method.                     **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 feb 2025     **/
/**                                 to   : 30 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This code greatly derives from        **/
/**                  "dgraph_redist.c" and                 **/
/**                  "dgraph_coarsen.c".                   **/
/**                                                        **/
/************************************************************/

/*
** The defines and includes.
*/

#define SCOTCH_DGRAPH_QUOTIENT

#include "module.h"
#include "common.h"
#include "comm.h"
#include "context.h"
#include "dgraph.h"
#include "dgraph_quotient.h"

/*****************************************/
/*                                       */
/* The edge hash table resizing routine. */
/*                                       */
/*****************************************/

static
int
dgraphQuotientHashResize (
DgraphQuotientHash * restrict * hashtabptr,
Gnum * const                    hashmaxptr,
Gnum * const                    hashmskptr,
Gnum                            vertlocnum)
{
  DgraphQuotientHash * restrict hashtab;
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

  if ((hashtab = memRealloc ((void*) *hashtabptr, (size_t) (hashsiz * sizeof (DgraphQuotientHash)))) == NULL) {
    errorPrint ("dgraphQuotientHashResize: out of memory");
    return (1);
  }
  *hashtabptr = hashtab;                          /* Old table no longer exists, even if an error occurs below */

  memSet (hashtab + hashold, ~0, hashold * sizeof (DgraphQuotientHash));

  for (hashbas = hashold - 1; hashtab[hashbas].vertlocnum == vertlocnum; hashbas --) ; /* Start index of first segment to reconsider is last empty slot */

  hashnnd = hashold;                              /* First segment to reconsider ends at the end of the old array */

  while (hashnnd != hashbas) {                    /* For each of the two segments to consider */
    Gnum                hashnum;

    for (hashnum = hashbas; hashnum < hashnnd; hashnum ++) { /* Re-compute position of vertices in new table */
      if (hashtab[hashnum].vertlocnum == vertlocnum) { /* If hash slot used in this pass                     */
        Gnum                vertlocend;
        Gnum                hashnew;

        vertlocend = hashtab[hashnum].vertlocend;
        for (hashnew = (vertlocend * DGRAPHQUOTIENTHASHPRIME) & hashmsk; ; hashnew = (hashnew + 1) & hashmsk) {
          if (hashnew == hashnum)                 /* If hash slot is the same      */
            break;                                /* There is nothing to do        */
          if (hashtab[hashnew].vertlocnum != vertlocnum) { /* If new slot is empty */
#ifdef SCOTCH_DEBUG_DGRAPH2
            if ((hashnew > hashnum) && (hashnew < hashnnd)) { /* If vertex is not moved either before its old position or after the end of the segment */
              errorPrint ("dgraphQuotientHashResize: internal error");
              return (1);
            }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
            hashtab[hashnew] = hashtab[hashnum];  /* Copy data to new slot */
            hashtab[hashnum].vertlocnum = ~0;     /* Make old slot empty   */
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

/******************************************/
/*                                        */
/* The edge array building subroutines.   */
/*                                        */
/******************************************/

#define DGRAPHQUOTIENTEDGENAME      dgraphQuotientEdgeLl
#define DGRAPHQUOTIENTEDLOTAB
#include "dgraph_quotient_edge.c"
#undef DGRAPHQUOTIENTEDLOTAB
#undef DGRAPHQUOTIENTEDGENAME

#define DGRAPHQUOTIENTEDGENAME      dgraphQuotientEdgeLu
#include "dgraph_quotient_edge.c"
#undef DGRAPHQUOTIENTEDGENAME

#define DGRAPHQUOTIENTEDGENAME      dgraphQuotientEdgeLn
#define DGRAPHQUOTIENTEDLONONE
#include "dgraph_quotient_edge.c"
#undef DGRAPHQUOTIENTEDLONONE
#undef DGRAPHQUOTIENTEDGENAME

#define DGRAPHQUOTIENTPARTTAB

#define DGRAPHQUOTIENTEDGENAME      dgraphQuotientEdgeLlPt
#define DGRAPHQUOTIENTEDLOTAB
#include "dgraph_quotient_edge.c"
#undef DGRAPHQUOTIENTEDLOTAB
#undef DGRAPHQUOTIENTEDGENAME

#define DGRAPHQUOTIENTEDGENAME      dgraphQuotientEdgeLuPt
#include "dgraph_quotient_edge.c"
#undef DGRAPHQUOTIENTEDGENAME

#define DGRAPHQUOTIENTEDGENAME      dgraphQuotientEdgeLnPt
#define DGRAPHQUOTIENTEDLONONE
#include "dgraph_quotient_edge.c"
#undef DGRAPHQUOTIENTEDLONONE
#undef DGRAPHQUOTIENTEDGENAME

#undef DGRAPHQUOTIENTPARTTAB

static DgraphQuotientEdgeFunc dgraphquotientedgefunctab[2][3] = { /* Indexed by presence of part array and kind of edge loads */
                                { dgraphQuotientEdgeLl,   dgraphQuotientEdgeLu,   dgraphQuotientEdgeLn   },
                                { dgraphQuotientEdgeLlPt, dgraphQuotientEdgeLuPt, dgraphQuotientEdgeLnPt } };

/******************************************/
/*                                        */
/* The threaded edge merging routines.    */
/*                                        */
/******************************************/

#ifndef DGRAPHQUOTIENTNOTHREAD

/* This routine aggregates a sum, max and or
** reduction of partial coarse graph parameters
** computed by multiple threads. The number of
** coarse edges is not reduced, as it is the
** sum of the numbers of coarse edges of the
** threads, which are all needed anyway.
*/

static
void
dgraphQuotientReduce (
DgraphQuotientThread * restrict const tlocptr,    /* Pointer to local thread block  */
DgraphQuotientThread * restrict const tremptr,    /* Pointer to remote thread block */
const void * const                    globptr)    /* Not used                       */
{
  (void) globptr;                                 /* No global data needed */

  tlocptr->velolocsum += tremptr->velolocsum;     /* Sum vertex loads        */
  if (tremptr->degrlocmax > tlocptr->degrlocmax)  /* Take maximum of degrees */
    tlocptr->degrlocmax = tremptr->degrlocmax;
  tlocptr->retuval |= tremptr->retuval;           /* Aggregate return values */
}

/* This routine performs a prefix scan
** sum operation on a single Gnum value,
** backed by a temporary area.
*/

static
void
dgraphQuotientScan (
Gnum * restrict const       tlocptr,              /* Pointer to local area   */
Gnum * restrict const       tremptr,              /* Pointer to remote area  */
const int                   srcpval,              /* Source phase value      */
const int                   dstpval,              /* Destination phase value */
const void * const          globptr)              /* Not used                */
{
  (void) globptr;                                 /* No global data needed */

  tlocptr[dstpval] = tlocptr[srcpval] + ((tremptr == NULL) ? 0 : tremptr[srcpval]);
}
#endif /* DGRAPHQUOTIENTNOTHREAD */

/* This routine is the threaded core of the
** merging of the edges of the coarse graph.
** Every thread merges the edges of the coarse
** vertices of its range into its own edge
** sub-array, which starts at an index computed
** from upper bounds on the numbers of coarse
** edges. Then, a scan operation yields the
** start index of the sub-array of every thread
** in the compact edge array, and every thread
** adjusts accordingly the vertex indices of its
** range. Moving the edge sub-arrays is left to
** the calling routine, as sub-arrays may
** overlap.
** When DGRAPHQUOTIENTNOTHREAD is set, this
** routine is launched on thread 0 only,
** whatever the number of threads of the
** context. Thread 0 then processes all the
** coarse vertices, its edge sub-array is
** already in place, and no scan or reduction
** is performed.
** It returns:
** - void  : in all cases.
*/

static
void
dgraphQuotient3 (
ThreadDescriptor * restrict const   descptr,
DgraphQuotientData * restrict const quotptr)
{
  int                 o;

  const int                             thrdnum     = threadNum (descptr);
  DgraphQuotientThread * restrict const thrdptr     = &quotptr->thrdtab[thrdnum];
  const Dgraph * restrict const         coargrafptr = quotptr->coargrafptr;
  const Gnum                            baseval     = coargrafptr->baseval;

  thrdptr->edgelocnbr = 0;                        /* Assume thread will do nothing */
  thrdptr->velolocsum = 0;
  thrdptr->degrlocmax = 0;
  o = 0;                                          /* Assume everything will be all right */

  if (thrdptr->vertlocbas < thrdptr->vertlocnnd) { /* If thread has coarse vertices to process */
    const size_t        coarhashsiz = quotptr->coarhashsiz * sizeof (DgraphQuotientHash);

    if ((thrdptr->hashtab = memAlloc (coarhashsiz)) == NULL) {
      errorPrint ("dgraphQuotient3: out of memory");
      o = 1;
    }
    else {
      memSet (thrdptr->hashtab, ~0, coarhashsiz);
      o = quotptr->edgefuncptr (quotptr, thrdptr); /* Merge edges of coarse vertices of range */
      memFree (thrdptr->hashtab);                 /* Hash table may have been resized         */
    }
  }

#ifndef DGRAPHQUOTIENTNOTHREAD
  thrdptr->scantab[0] = thrdptr->edgelocnbr;      /* All threads, including idle and failed ones, must take part */
  threadScan (descptr, &thrdptr->scantab[0], sizeof (DgraphQuotientThread), (ThreadScanFunc) dgraphQuotientScan, NULL);
  thrdptr->edgelocdst = thrdptr->scantab[0] - thrdptr->edgelocnbr + baseval; /* Start index in compact edge array */

  if ((o == 0) && (thrdptr->edgelocdst != thrdptr->edgelocbas)) { /* If vertex indices of range have to be adjusted */
    Gnum                coarvertlocnum;
    Gnum                coaredgelocdlt;

    Gnum * restrict const coarvertloctax = coargrafptr->vertloctax;

    for (coarvertlocnum = thrdptr->vertlocbas, coaredgelocdlt = thrdptr->edgelocbas - thrdptr->edgelocdst;
         coarvertlocnum < thrdptr->vertlocnnd; coarvertlocnum ++)
      coarvertloctax[coarvertlocnum] -= coaredgelocdlt;
  }
#else /* DGRAPHQUOTIENTNOTHREAD */
  thrdptr->edgelocdst = baseval;                  /* Edge sub-array of thread 0 is already in place */
#endif /* DGRAPHQUOTIENTNOTHREAD */

  thrdptr->retuval = o;                           /* Value to be reduced, if several threads */
#ifndef DGRAPHQUOTIENTNOTHREAD
  threadReduce (descptr, thrdptr, sizeof (DgraphQuotientThread), (ThreadReduceFunc) dgraphQuotientReduce, 0, NULL);
#endif /* DGRAPHQUOTIENTNOTHREAD */
}

/******************************************/
/*                                        */
/* The distributed quotienting routines.  */
/*                                        */
/******************************************/

/* This routine builds a distributed graph
** from the distributed fine graph topology
** and a fine to quotient array, which has to
** be of the size of the number of local and
** ghost vertices of the fine graph, and the
** local part of which only has to be filled.
** Coarse vertices are distributed according
** to the given vertex range array if it is
** not NULL, else evenly.
** Local fine vertices whose coarse vertex is
** local are read directly from the fine graph
** arrays. Other ones are sent to the process
** which owns their coarse vertex, as a record
** made of: the coarse vertex index, the number
** of coarse neighbors of the fine vertex, the
** load of the fine vertex (if vertex loads
** are built and the fine graph has some), and,
** for each such coarse neighbor, its index and
** the load of the fine edge (if edge loads are
** built and the fine graph has some).
** When a part array is given, edges whose ends
** belong to different parts are dropped.
** When DGRAPHQUOTIENTLOCL is set, all coarse
** vertices of local fine vertices are local,
** so that no data has to be exchanged: the
** only collective operation is that of
** dgraphBuild2(), which carries errors.
** Every coarse vertex must receive at least
** one fine vertex. This is checked by the
** owner of each coarse vertex, at no extra
** communication cost, the error being
** propagated by the collective of
** dgraphBuild2().
** Coarse edges are merged by multiple threads,
** over ranges of coarse vertices. The order of
** the fine vertices of every coarse vertex, and
** thus the coarse graph, do not depend on the
** number of threads.
** It returns:
** - 0  : if the graph has been coarsened.
** - 1  : on error.
*/

int
dgraphQuotient2 (
Dgraph * restrict const       finegrafptr,        /*+ Graph to coarsen                                      +*/
Dgraph * restrict const       coargrafptr,        /*+ Quotient graph to build                               +*/
const Gnum * restrict const   coargsttab,         /*+ Pointer to un-based fine-to-coarse array, with ghosts +*/
const Gnum                    coarvertnbr,        /*+ Number of coarse vertices                             +*/
const Cnum * restrict const   coarprocvrttab,     /*+ Coarse vertex range array, or NULL for even spread    +*/
const Gnum * restrict const   partgsttax,         /*+ Based part array, ghosts included, or NULL            +*/
const int                     flagval,            /*+ Flags                                                 +*/
Context * restrict const      contptr)            /*+ Execution context                                     +*/
{
  DgraphQuotientData            quotdat;
  const Gnum * restrict         coargsttax;
  int * restrict                fineprocloctax;   /* Array of process destinations of local vertices     */
  Gnum                          fineproclocsiz;   /* Size of process destination array                   */
  Gnum * restrict               coarvrefloctax;   /* Start of fine vertex references of coarse vertices  */
  Gnum * restrict               finevrefloctab;   /* Array of fine vertex references                     */
  Gnum                          finevreflocnbr;   /* Number of fine vertex references                    */
  Gnum                          finevertlocnum;
  Gnum                          fineedgelocnum;
  Gnum                          coarvertlocadj;
  Gnum                          coarvertlocnum;
  Gnum                          coarvertglbnum;
  Gnum                          coarvelolocsiz;   /* Size of coarse vertex load array                    */
  Gnum                          coaredgelocsiz;   /* Upper bound on number of local coarse edges         */
  Gnum                          coaredlolocsiz;   /* Size of coarse edge load array                      */
  Gnum                          coaredgelocnbr;
  Gnum                          coarcostlocnbr;   /* Overall cost of coarse vertices, for thread ranges  */
  Gnum                          coarhashsiz;      /* Hash table size                                     */
  Cnum * restrict               dsndcnttab;       /* Count array for sent data                           */
  Cnum * restrict               dsnddsptab;       /* Displacement array for sent data                    */
  Cnum * restrict               drcvcnttab;       /* Count array for received data                       */
  Cnum * restrict               drcvdsptab;       /* Displacement array for received data                */
  int                           flveval;          /* Number of data to send per vertex                   */
  int                           fledval;          /* Number of data to send per edge                     */
  Gnum *                        drcvdattab;       /* Receive array for vertex and edge data [norestrict] */
  Gnum *                        dsnddattab;       /* Send array for vertex and edge data [norestrict]    */
  Cnum                          drcvdatnbr;       /* Amount of data to allocate                          */
  Cnum                          dsnddatnbr;
  Cnum                          drcvdatidx;
  Cnum                          dsnddatidx;
  Gnum                          dstvertlocnbr;    /* Number of received fine vertices                    */
  Gnum                          dstedgelocnbr;    /* Number of received fine edges                       */
  Cnum                          dstvertloctmp;    /* Vertex and edge numbers, as (Cnum)s                 */
  Cnum                          dstedgeloctmp;
  DgraphQuotientThread *        thrdtab;
  int                           thrdnbr;          /* Number of threads which merge edges                 */
  int                           thrdnum;
  int                           cheklocval;
  int                           chekglbval;
  int                           procnum;

  const int                     procglbnbr     = finegrafptr->procglbnbr;
  const int                     proclocnum     = finegrafptr->proclocnum;
  const Gnum                    baseval        = finegrafptr->baseval;
  const Gnum * restrict const   finevertloctax = finegrafptr->vertloctax;
  const Gnum * restrict const   finevendloctax = finegrafptr->vendloctax;
  const Gnum * restrict const   fineedgegsttax = finegrafptr->edgegsttax;
  const Gnum * restrict const   fineveloloctax = ((flagval & DGRAPHQUOTIENTVELO) != 0) ? finegrafptr->veloloctax : NULL; /* Fine loads used only if coarse loads built */
  const Gnum * restrict const   fineedloloctax = ((flagval & DGRAPHQUOTIENTEDLO) != 0) ? finegrafptr->edloloctax : NULL;

  coargrafptr->flagval   |= (DGRAPHFREEALL ^ DGRAPHFREECOMM) | DGRAPHVERTGROUP | DGRAPHEDGEGROUP;
  coargrafptr->baseval    = baseval;
  coargrafptr->vertglbnbr = coarvertnbr;
  coargrafptr->vertlocnbr = (coarprocvrttab != NULL) /* Use provided distribution, or spread coarse vertices evenly */
                            ? (Gnum) (coarprocvrttab[proclocnum + 1] - coarprocvrttab[proclocnum])
                            : DATASIZE (coarvertnbr, procglbnbr, proclocnum);
  coargrafptr->vertlocnnd = coargrafptr->vertlocnbr + baseval;
  coargrafptr->proclocnum = proclocnum;
  coarvertlocadj = (coarprocvrttab != NULL)
                   ? ((Gnum) coarprocvrttab[proclocnum] - baseval)
                   : DATASCAN (coarvertnbr, procglbnbr, proclocnum);
#ifdef SCOTCH_DEBUG_DGRAPH2
  if ((coarprocvrttab != NULL) &&
      ((Gnum) (coarprocvrttab[procglbnbr] - coarprocvrttab[0]) != coarvertnbr)) {
    errorPrint ("dgraphQuotient2: invalid parameters");
    return (1);
  }
  if (((flagval & DGRAPHQUOTIENTLOCL) != 0) && (coarprocvrttab == NULL)) {
    errorPrint ("dgraphQuotient2: invalid flags");
    return (1);
  }
#endif /* SCOTCH_DEBUG_DGRAPH2 */

  if (dgraphHaloSync (finegrafptr, (byte *) coargsttab, GNUM_MPI) != 0) { /* Share coarse vertex indices */
    errorPrint ("dgraphQuotient2: cannot propagate coarse vertex indices");
    return (1);
  }
  coargsttax = coargsttab - baseval;              /* Array is restricted after halo */

  cheklocval     = 1;                             /* Assume an error   */
  finevreflocnbr = 0;                             /* No references yet */
  dsndcnttab     = NULL;
  thrdtab        = NULL;
  coarvelolocsiz = ((flagval & DGRAPHQUOTIENTVELO) != 0) ? coargrafptr->vertlocnbr : 0;

  if (memAllocGroup ((void **) (void *)
                     &coargrafptr->vertloctax, (size_t) ((coargrafptr->vertlocnbr + 1) * sizeof (Gnum)), /* Create compact array */
                     &coargrafptr->veloloctax, (size_t) (coarvelolocsiz                * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphQuotient2: out of memory (1)");
    goto fail1;                                   /* Coarse graph arrays are still NULL */
  }
  coargrafptr->vertloctax -= baseval;
  coargrafptr->vendloctax  = coargrafptr->vertloctax + 1;
  coargrafptr->veloloctax  = ((flagval & DGRAPHQUOTIENTVELO) != 0) ? (coargrafptr->veloloctax - baseval) : NULL;

  if (memAllocGroup ((void **) (void *)           /* Allocate distributed graph private data */
                     &coargrafptr->procdsptab, (size_t) ((procglbnbr + 1) * sizeof (Cnum)),
                     &coargrafptr->procvrttab, (size_t) ((procglbnbr + 1) * sizeof (Cnum)),
                     &coargrafptr->proccnttab, (size_t) (procglbnbr       * sizeof (Cnum)),
                     &coargrafptr->procngbtab, (size_t) (procglbnbr       * sizeof (int)),
                     &coargrafptr->procrcvtab, (size_t) (procglbnbr       * sizeof (Cnum)),
                     &coargrafptr->procsndtab, (size_t) (procglbnbr       * sizeof (Cnum)), NULL) == NULL) {
    errorPrint ("dgraphQuotient2: out of memory (2)");
    goto fail1;
  }

  coargrafptr->procvrttab[0] = baseval;
  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    coargrafptr->procvrttab[procnum + 1] = (coarprocvrttab != NULL)
                                           ? coarprocvrttab[procnum + 1]
                                           : (Cnum) (DATASCAN (coarvertnbr, procglbnbr, procnum + 1) + baseval);
    coargrafptr->proccnttab[procnum] = coargrafptr->procvrttab[procnum + 1] - coargrafptr->procvrttab[procnum];
  }

  fineproclocsiz = ((flagval & DGRAPHQUOTIENTLOCL) != 0) ? 0 : finegrafptr->vertlocnbr;
  if (memAllocGroup ((void **) (void *)
                     &dsndcnttab,     (size_t) ((procglbnbr * 2)              * sizeof (Cnum)),
                     &drcvcnttab,     (size_t) ((procglbnbr * 2)              * sizeof (Cnum)),
                     &coarvrefloctax, (size_t) ((coargrafptr->vertlocnbr + 1) * sizeof (Gnum)),
                     &fineprocloctax, (size_t) (fineproclocsiz                * sizeof (int)), NULL) == NULL) {
    errorPrint ("dgraphQuotient2: out of memory (3)");
    goto fail1;
  }
  memSet (dsndcnttab, 0, procglbnbr * 2 * sizeof (Cnum)); /* Some process might not send data to some other processes  */
  memSet (drcvcnttab, 0, procglbnbr * 2 * sizeof (Cnum)); /* Nothing received when coarse vertices are local           */
  memSet (coarvrefloctax, 0, (coargrafptr->vertlocnbr + 1) * sizeof (Gnum)); /* No reference yet for any coarse vertex */
  memSet (coargrafptr->vertloctax + baseval, 0, (coargrafptr->vertlocnbr + 1) * sizeof (Gnum)); /* TRICK: count edges  */
  coarvrefloctax -= baseval;
  fineprocloctax -= baseval;

  for (finevertlocnum = baseval; finevertlocnum < finegrafptr->vertlocnnd; finevertlocnum ++) { /* Count references and data to send to each process */
    Gnum                fineedgekptnbr;           /* Number of fine edges kept */

    coarvertglbnum = coargsttax[finevertlocnum];
    if ((coarvertglbnum < baseval) || (coarvertglbnum >= (coarvertnbr + baseval))) {
      errorPrint ("dgraphQuotient2: invalid coarse vertex index");
      goto fail1;
    }
    for (fineedgelocnum = finevertloctax[finevertlocnum], fineedgekptnbr = 0;
         fineedgelocnum < finevendloctax[finevertlocnum]; fineedgelocnum ++) {
      Gnum                finevertgstend;

      finevertgstend = fineedgegsttax[fineedgelocnum];
      if (((partgsttax == NULL) || (partgsttax[finevertgstend] == partgsttax[finevertlocnum])) &&
          (coargsttax[finevertgstend] != coarvertglbnum))
        fineedgekptnbr ++;                        /* One more edge kept */
    }

    coarvertlocnum = coarvertglbnum - coarvertlocadj;
    if ((coarvertlocnum >= baseval) && (coarvertlocnum < coargrafptr->vertlocnnd)) { /* If coarse vertex is local */
      coarvrefloctax[coarvertlocnum] ++;          /* One more reference for this coarse vertex                    */
      coargrafptr->vertloctax[coarvertlocnum] += fineedgekptnbr;
      finevreflocnbr ++;
      if ((flagval & DGRAPHQUOTIENTLOCL) == 0)
        fineprocloctax[finevertlocnum] = proclocnum;
    }
    else {                                        /* Coarse vertex is remote */
      int                 procmin;
      int                 procmax;

      if ((flagval & DGRAPHQUOTIENTLOCL) != 0) {
        errorPrint ("dgraphQuotient2: coarse vertex index not local");
        goto fail1;
      }
      for (procmin = 0, procmax = procglbnbr; (procmax - procmin) > 1; ) { /* Find owner process by dichotomy; empty processes are skipped */
        int                 procmed;

        procmed = (procmax + procmin) / 2;
        if (coargrafptr->procvrttab[procmed] <= coarvertglbnum)
          procmin = procmed;
        else
          procmax = procmed;
      }
      fineprocloctax[finevertlocnum] = procmin;

      dsndcnttab[2 * procmin] ++;                 /* One more vertex */
      dsndcnttab[2 * procmin + 1] += (Cnum) fineedgekptnbr;
    }
  }

  cheklocval = 0;                                 /* Everything went well */
fail1:
#ifdef SCOTCH_DEBUG_DGRAPH2
  if (MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, finegrafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphQuotient2: communication error (1)");
    chekglbval = 1;
  }
#else /* SCOTCH_DEBUG_DGRAPH2 */
  chekglbval = cheklocval;
#endif /* SCOTCH_DEBUG_DGRAPH2 */
  if (chekglbval != 0) {
    if ((flagval & DGRAPHQUOTIENTLOCL) != 0)      /* If no exchange, error is propagated by dgraphBuild2() */
      goto fail3;
    goto fail2;
  }

  fledval = (fineedloloctax != NULL) ? 2 : 1;     /* Coarse end vertex, and edge load if any              */
  flveval = (fineveloloctax != NULL) ? 3 : 2;     /* Coarse vertex, coarse degree, and vertex load if any */

  dsnddsptab = coargrafptr->procrcvtab;           /* TRICK: use private arrays as temporary displacement arrays */
  drcvdsptab = coargrafptr->procsndtab;
  if ((flagval & DGRAPHQUOTIENTLOCL) == 0) {      /* If data may have to be exchanged               */
    if (MPI_Alltoall (dsndcnttab, 2, CNUM_MPI,    /* Get amounts of vertex and edge data to receive */
                      drcvcnttab, 2, CNUM_MPI, finegrafptr->proccomm) != MPI_SUCCESS) {
      errorPrint ("dgraphQuotient2: communication error (2)");
      goto fail2;
    }
  }

  for (procnum = 0, drcvdatidx = dsnddatidx = 0, dstvertloctmp = dstedgeloctmp = 0;
       procnum < procglbnbr; procnum ++) {        /* Compute start indices for data send and receive arrays */
    Cnum                dsndcntval;
    Cnum                drcvcntval;

    dsndcntval = dsndcnttab[2 * procnum] * flveval + dsndcnttab[2 * procnum + 1] * fledval;
    drcvcntval = drcvcnttab[2 * procnum] * flveval + drcvcnttab[2 * procnum + 1] * fledval;
    dstvertloctmp += drcvcnttab[2 * procnum];     /* Accumulate number of vertices and edges */
    dstedgeloctmp += drcvcnttab[2 * procnum + 1];

    dsnddsptab[procnum] = dsnddatidx;
    dsnddatidx += dsndcntval;
    drcvdsptab[procnum] = drcvdatidx;
    drcvdatidx += drcvcntval;
  }

  dsnddatnbr = dsnddatidx;                        /* Preserve amount of data to allocate for sending and receiving */
  drcvdatnbr = drcvdatidx;

  for (procnum = procglbnbr - 1; procnum >= 0; procnum --) { /* Compute count arrays for data send and receive arrays */
    Cnum                dsnddspval;
    Cnum                drcvdspval;

    dsnddspval = dsnddsptab[procnum];
    dsndcnttab[procnum] = dsnddatidx - dsnddspval;
    dsnddatidx = dsnddspval;
    drcvdspval = drcvdsptab[procnum];
    drcvcnttab[procnum] = drcvdatidx - drcvdspval;
    drcvdatidx = drcvdspval;
  }

  dstvertlocnbr = (Gnum) dstvertloctmp;
  dstedgelocnbr = (Gnum) dstedgeloctmp;
  for (coarvertlocnum = baseval, coaredgelocsiz = dstedgelocnbr; /* Compute upper bound on number of local coarse edges */
       coarvertlocnum < coargrafptr->vertlocnnd; coarvertlocnum ++)
    coaredgelocsiz += coargrafptr->vertloctax[coarvertlocnum];
  finevreflocnbr += dstvertlocnbr;

  cheklocval     = 0;                             /* Assume everything will be all right */
  coaredlolocsiz = ((flagval & DGRAPHQUOTIENTEDLO) != 0) ? coaredgelocsiz : 0;
  if (memAllocGroup ((void **) (void *)
                     &coargrafptr->edgeloctax, (size_t) ((coaredgelocsiz + coaredlolocsiz) * sizeof (Gnum)),
                     &dsnddattab,              (size_t) (dsnddatnbr * sizeof (Gnum)),
                     &drcvdattab,              (size_t) (drcvdatnbr * sizeof (Gnum)),
                     &finevrefloctab,          (size_t) (finevreflocnbr * sizeof (Gnum)), NULL) == NULL) { /* TRICK: freed when edge array is shrunk */
    errorPrint ("dgraphQuotient2: out of memory (4)");
    cheklocval = 1;
  }
  if ((flagval & DGRAPHQUOTIENTLOCL) != 0) {      /* If no exchange, error is propagated by dgraphBuild2() */
    if (cheklocval != 0)
      goto fail3;
  }
  else {
#ifdef SCOTCH_DEBUG_DGRAPH2
    if (MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, finegrafptr->proccomm) != MPI_SUCCESS) {
      errorPrint ("dgraphQuotient2: communication error (3)");
      chekglbval = 1;
    }
#else /* SCOTCH_DEBUG_DGRAPH2 */
    chekglbval = cheklocval;
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    if (chekglbval != 0)
      goto fail2;
  }
  coargrafptr->edgeloctax -= baseval;
  coargrafptr->edloloctax  = ((flagval & DGRAPHQUOTIENTEDLO) != 0) ? (coargrafptr->edgeloctax + coaredgelocsiz) : NULL;

  if ((flagval & DGRAPHQUOTIENTLOCL) == 0) {      /* If data may have to be exchanged */
    for (finevertlocnum = baseval; finevertlocnum < finegrafptr->vertlocnnd; finevertlocnum ++) { /* Record data to send */
      Gnum                fineedgelocnnd;
      Cnum                dsnddegidx;             /* Index of degree slot */
      Gnum                coardegrval;
      int                 procngbnum;

      procngbnum = fineprocloctax[finevertlocnum]; /* Retrieve destination process number                         */
      if (procngbnum == proclocnum)               /* If coarse vertex is local, fine vertex will be read directly */
        continue;

      dsnddatidx     = dsnddsptab[procngbnum];
      coarvertglbnum = coargsttax[finevertlocnum];

      dsnddattab[dsnddatidx ++] = coarvertglbnum; /* Record coarse vertex number */
      dsnddegidx = dsnddatidx ++;                 /* Degree will be set later    */
      if (fineveloloctax != NULL)
        dsnddattab[dsnddatidx ++] = fineveloloctax[finevertlocnum]; /* Record vertex load if needed */

      for (fineedgelocnum = finevertloctax[finevertlocnum], fineedgelocnnd = finevendloctax[finevertlocnum], coardegrval = 0;
           fineedgelocnum < fineedgelocnnd; fineedgelocnum ++) {
        Gnum                finevertgstend;
        Gnum                coarvertend;

        finevertgstend = fineedgegsttax[fineedgelocnum];
        if ((partgsttax != NULL) && (partgsttax[finevertgstend] != partgsttax[finevertlocnum])) /* If edge across parts, drop it */
          continue;
        coarvertend = coargsttax[finevertgstend];
        if (coarvertend != coarvertglbnum) {      /* If edge is not collapsed  */
          dsnddattab[dsnddatidx ++] = coarvertend; /* Record coarse end vertex */
          if (fineedloloctax != NULL)
            dsnddattab[dsnddatidx ++] = fineedloloctax[fineedgelocnum]; /* Record edge load if needed */
          coardegrval ++;
        }
      }
      dsnddattab[dsnddegidx] = coardegrval;       /* Record number of coarse neighbors */
      dsnddsptab[procngbnum] = dsnddatidx;
    }

    for (procnum = 0, dsnddatidx = 0;             /* Recompute dsnddsptab */
         procnum < procglbnbr; procnum ++) {
      dsnddsptab[procnum] = dsnddatidx;
      dsnddatidx += dsndcnttab[procnum];
    }

    if (commAlltoallv (dsnddattab, dsndcnttab, dsnddsptab, GNUM_MPI, /* Exchange graph data */
                       drcvdattab, drcvcnttab, drcvdsptab, GNUM_MPI, finegrafptr->proccomm) != MPI_SUCCESS) {
      errorPrint ("dgraphQuotient2: communication error (4)");
      goto fail2;
    }

    for (drcvdatidx = 0; drcvdatidx < drcvdatnbr; ) { /* Count received fine vertices and edges per coarse vertex */
      Gnum                finedegrval;

      coarvertlocnum = drcvdattab[drcvdatidx ++] - coarvertlocadj; /* Get local coarse vertex index */
#ifdef SCOTCH_DEBUG_DGRAPH2
      if ((coarvertlocnum < baseval) || (coarvertlocnum >= coargrafptr->vertlocnnd)) {
        errorPrint ("dgraphQuotient2: internal error (1)");
        goto fail3;
      }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
      finedegrval = drcvdattab[drcvdatidx];
      coarvrefloctax[coarvertlocnum] ++;
      coargrafptr->vertloctax[coarvertlocnum] += finedegrval;
      drcvdatidx += (flveval - 1) + finedegrval * fledval; /* Skip to next fine vertex record */
    }
  }

  for (coarvertlocnum = baseval; coarvertlocnum < coargrafptr->vertlocnnd; coarvertlocnum ++) {
    if (coarvrefloctax[coarvertlocnum] == 0) {    /* If some local coarse vertex is empty: user error, checked in all builds */
      errorPrint ("dgraphQuotient2: empty coarse vertex (" GNUMSTRING ")", coarvertlocnum + coarvertlocadj);
      goto fail3;                                 /* Error will be propagated by dgraphBuild2 */
    }
  }

  {                                               /* Turn counts into start indices */
    Gnum                finevreflocidx;
    Gnum                coaredgelocidx;

    for (coarvertlocnum = baseval, finevreflocidx = 0, coaredgelocidx = baseval;
         coarvertlocnum < coargrafptr->vertlocnnd; coarvertlocnum ++) {
      Gnum                finevrefloctmp;
      Gnum                coaredgeloctmp;

      finevrefloctmp = coarvrefloctax[coarvertlocnum];
      coaredgeloctmp = coargrafptr->vertloctax[coarvertlocnum];
      coarvrefloctax[coarvertlocnum]          = finevreflocidx;
      coargrafptr->vertloctax[coarvertlocnum] = coaredgelocidx; /* TRICK: start of edge sub-array from upper bounds */
      finevreflocidx += finevrefloctmp;
      coaredgelocidx += coaredgeloctmp;
    }
    coarvrefloctax[coarvertlocnum]          = finevreflocidx;
    coargrafptr->vertloctax[coarvertlocnum] = coaredgelocidx;
#ifdef SCOTCH_DEBUG_DGRAPH2
    if ((finevreflocidx != finevreflocnbr) || ((coaredgelocidx - baseval) != coaredgelocsiz)) {
      errorPrint ("dgraphQuotient2: internal error (2)");
      goto fail3;
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
  }

  for (finevertlocnum = baseval; finevertlocnum < finegrafptr->vertlocnnd; finevertlocnum ++) { /* Fill references, local ones first */
    coarvertlocnum = coargsttax[finevertlocnum] - coarvertlocadj;
    if ((coarvertlocnum >= baseval) && (coarvertlocnum < coargrafptr->vertlocnnd))
      finevrefloctab[coarvrefloctax[coarvertlocnum] ++] = finevertlocnum;
  }
  for (drcvdatidx = 0; drcvdatidx < drcvdatnbr; ) { /* Then received ones, in order of reception */
    coarvertlocnum = drcvdattab[drcvdatidx ++] - coarvertlocadj;
    finevrefloctab[coarvrefloctax[coarvertlocnum] ++] = ~((Gnum) drcvdatidx); /* Record index of degree slot */
    drcvdatidx += (flveval - 1) + drcvdattab[drcvdatidx] * fledval;
  }
  memMov (coarvrefloctax + baseval + 1, coarvrefloctax + baseval, coargrafptr->vertlocnbr * sizeof (Gnum)); /* Restore start indices */
  coarvrefloctax[baseval] = 0;

#ifndef DGRAPHQUOTIENTNOTHREAD
  thrdnbr = contextThreadNbr (contptr);
#else /* DGRAPHQUOTIENTNOTHREAD */
  thrdnbr = 1;                                    /* Routine will be run on thread 0 only */
#endif /* DGRAPHQUOTIENTNOTHREAD */
  if ((thrdtab = memAlloc (thrdnbr * sizeof (DgraphQuotientThread))) == NULL) {
    errorPrint ("dgraphQuotient2: out of memory (5)");
    goto fail3;
  }

  coarcostlocnbr = coaredgelocsiz + coargrafptr->vertlocnbr; /* Balance threads with respect to edges and vertices */
  for (thrdnum = 0; thrdnum < thrdnbr; thrdnum ++) { /* Compute ranges of coarse vertices of all threads           */
    Gnum                coarvertlocmin;
    Gnum                coarvertlocmax;
    Gnum                coarcostlocval;

    coarcostlocval = (Gnum) DATASCAN (coarcostlocnbr, thrdnbr, thrdnum);
    for (coarvertlocmin = baseval, coarvertlocmax = coargrafptr->vertlocnnd; /* Find first vertex of range by dichotomy */
         coarvertlocmin < coarvertlocmax; ) {
      Gnum                coarvertlocmed;

      coarvertlocmed = (coarvertlocmin + coarvertlocmax) / 2;
      if (((coargrafptr->vertloctax[coarvertlocmed] - baseval) + (coarvertlocmed - baseval)) < coarcostlocval)
        coarvertlocmin = coarvertlocmed + 1;
      else
        coarvertlocmax = coarvertlocmed;
    }
    thrdtab[thrdnum].vertlocbas = coarvertlocmin;
    thrdtab[thrdnum].edgelocbas = coargrafptr->vertloctax[coarvertlocmin];
    if (thrdnum > 0)
      thrdtab[thrdnum - 1].vertlocnnd = coarvertlocmin;
  }
  thrdtab[thrdnbr - 1].vertlocnnd = coargrafptr->vertlocnnd;

  for (coarhashsiz = 32; coarhashsiz < finegrafptr->degrglbmax; coarhashsiz <<= 1) ; /* Compute size of hash table */
  coarhashsiz <<= 1;                              /* Hash table will be filled at most to 1/4 of its capacity      */

  quotdat.finegrafptr    = finegrafptr;
  quotdat.coargrafptr    = coargrafptr;
  quotdat.coargsttax     = coargsttax;
  quotdat.partgsttax     = partgsttax;
  quotdat.coarvrefloctax = coarvrefloctax;
  quotdat.finevrefloctab = finevrefloctab;
  quotdat.drcvdattab     = drcvdattab;
  quotdat.coarhashsiz    = coarhashsiz;
  quotdat.thrdtab        = thrdtab;
  quotdat.edgefuncptr    = dgraphquotientedgefunctab[(partgsttax != NULL) ? 1 : 0]
                                                    [((flagval & DGRAPHQUOTIENTEDLO) == 0) ? 2 : ((fineedloloctax != NULL) ? 0 : 1)];

#ifndef DGRAPHQUOTIENTNOTHREAD
  contextThreadLaunch       (contptr, (ThreadFunc) dgraphQuotient3, (void *) &quotdat);
#else /* DGRAPHQUOTIENTNOTHREAD */
  contextThreadLaunchSingle (contptr, (ThreadFunc) dgraphQuotient3, (void *) &quotdat);
#endif /* DGRAPHQUOTIENTNOTHREAD */

  if (thrdtab[0].retuval != 0)                    /* If some thread failed */
    goto fail3;

  for (thrdnum = 0, coaredgelocnbr = 0; thrdnum < thrdnbr; thrdnum ++) { /* Compact edge sub-arrays, in ascending order */
    if ((thrdtab[thrdnum].edgelocnbr > 0) &&
        (thrdtab[thrdnum].edgelocdst != thrdtab[thrdnum].edgelocbas))
      memMov (coargrafptr->edgeloctax + thrdtab[thrdnum].edgelocdst,
              coargrafptr->edgeloctax + thrdtab[thrdnum].edgelocbas,
              thrdtab[thrdnum].edgelocnbr * sizeof (Gnum));
    coaredgelocnbr += thrdtab[thrdnum].edgelocnbr; /* Sum numbers of coarse edges of threads */
  }
  if (coargrafptr->edloloctax != NULL) {          /* Compact edge load sub-arrays right after edge array */
    for (thrdnum = 0; thrdnum < thrdnbr; thrdnum ++) {
      if (thrdtab[thrdnum].edgelocnbr > 0)
        memMov (coargrafptr->edgeloctax + coaredgelocnbr + thrdtab[thrdnum].edgelocdst,
                coargrafptr->edloloctax + thrdtab[thrdnum].edgelocbas,
                thrdtab[thrdnum].edgelocnbr * sizeof (Gnum));
    }
  }
  coargrafptr->vertloctax[coargrafptr->vertlocnnd] = coaredgelocnbr + baseval; /* Mark end of compact edge array */
  coargrafptr->edgelocnbr =
  coargrafptr->edgelocsiz = coaredgelocnbr;       /* Array is compact */

  {
    Gnum *              coaredgeloctab;           /* TRICK: also frees send, receive and reference arrays */

    if ((coaredgeloctab = memRealloc (coargrafptr->edgeloctax + baseval, coaredgelocnbr * (((flagval & DGRAPHQUOTIENTEDLO) != 0) ? 2 : 1) * sizeof (Gnum))) != NULL) /* Shrinking should never fail */
      coargrafptr->edgeloctax = coaredgeloctab - baseval;
    coargrafptr->edloloctax = ((flagval & DGRAPHQUOTIENTEDLO) != 0) ? (coargrafptr->edgeloctax + coaredgelocnbr) : NULL;
  }

  coargrafptr->velolocsum = ((flagval & DGRAPHQUOTIENTVELO) != 0) ? thrdtab[0].velolocsum : coargrafptr->vertlocnbr;
  coargrafptr->degrglbmax = thrdtab[0].degrlocmax; /* Save local maximum degree before subsequent reduction */

  memFree (thrdtab);
  thrdtab = NULL;
  memFree (dsndcnttab);                           /* Free group leader of count and reference index arrays */
  dsndcnttab = NULL;

  if (dgraphBuild2 (coargrafptr, baseval, coargrafptr->vertlocnbr, coargrafptr->vertlocnbr,
                    coargrafptr->vertloctax, coargrafptr->vendloctax, coargrafptr->veloloctax, coargrafptr->velolocsum, NULL, NULL,
                    coargrafptr->edgelocnbr, coargrafptr->edgelocsiz, coargrafptr->edgeloctax, NULL, coargrafptr->edloloctax,
                    coargrafptr->degrglbmax) != 0) { /* Collective, may also carry errors of other processes */
    errorPrint ("dgraphQuotient2: cannot build quotient graph");
    goto fail2;
  }

#ifdef SCOTCH_DEBUG_DGRAPH2
  if (dgraphCheck (coargrafptr) != 0) {           /* Check graph consistency */
    errorPrint ("dgraphQuotient2: inconsistent graph data");
    dgraphFree (coargrafptr);
    return (1);
  }
#endif /* SCOTCH_DEBUG_DGRAPH2 */

  return (0);

fail3:                                            /* Local error after data exchange: propagate it through the collective of dgraphBuild2 */
  dgraphBuild2 (coargrafptr, baseval, -1, -1, NULL, NULL, NULL, 0, NULL, NULL, 0, 0, NULL, NULL, NULL, 0);
fail2:
  if (thrdtab != NULL)
    memFree (thrdtab);
  if (dsndcnttab != NULL)
    memFree (dsndcnttab);                         /* Free group leader */
  dgraphFree (coargrafptr);

  return (1);
}

/* This routine builds a distributed graph
** from the distributed fine graph topology
** and a user-provided fine to quotient
** array, the local part of which only has to
** be filled. Coarse vertices are spread
** evenly across processes, and coarse vertex
** and edge loads are always built.
** It returns:
** - 0  : if the graph has been coarsened.
** - 1  : on error.
*/

int
dgraphQuotient (
Dgraph * restrict const       finegrafptr,        /*+ Graph to coarsen                                       +*/
Dgraph * restrict const       coargrafptr,        /*+ Quotient graph to build                                +*/
const Gnum * restrict const   coargsttab,         /*+ Pointer to un-based user-provided fine-to-coarse array +*/
const Gnum                    coarvertnbr,        /*+ User-provided number of coarse vertices                +*/
Context * restrict const      contptr)
{
  return (dgraphQuotient2 (finegrafptr, coargrafptr, coargsttab, coarvertnbr, NULL, NULL,
                           DGRAPHQUOTIENTVELO | DGRAPHQUOTIENTEDLO, contptr));
}
