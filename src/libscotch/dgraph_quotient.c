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
/**                                 to   : 24 dec 2026     **/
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
#include "dgraph.h"
#include "dgraph_quotient.h"

static
int
dgraphQuotientHashResize (
DGraphQuotientHash * restrict * hashtabptr,
Gnum * const                    hashmaxptr,
Gnum * const                    hashmskptr,
Gnum                            coarvertlocnum)
{
  DGraphQuotientHash * restrict hashtab;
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

  if ((hashtab = memRealloc ((void*) *hashtabptr, (size_t) (hashsiz * sizeof (DGraphQuotientHash)))) == NULL) {
    errorPrint ("dgraphQuotientHashResize: out of memory");
    return (1);
  }

  memSet (hashtab + hashold, ~0, hashold * sizeof (DGraphQuotientHash));

  for (hashbas = hashold - 1; hashtab[hashbas].coarvertlocnum == coarvertlocnum; hashbas --) ; /* Start index of first segment to reconsider is last empty slot */

  hashnnd = hashold;                              /* First segment to reconsider ends at the end of the old array */

  while (hashnnd != hashbas) {                    /* For each of the two segments to consider */
    Gnum                hashnum;

    for (hashnum = hashbas; hashnum < hashnnd; hashnum ++) { /* Re-compute position of vertices in new table */
      if (hashtab[hashnum].coarvertlocnum == coarvertlocnum) { /* If hash slot used in this pass             */
        Gnum                coarvertlocend;
        Gnum                hashnew;

        coarvertlocend = hashtab[hashnum].coarvertlocend;
        for (hashnew = (coarvertlocend * DGRAPHQUOTIENTHASHPRIME) & hashmsk; ; hashnew = (hashnew + 1) & hashmsk) {
          if (hashnew == hashnum)                 /* If hash slot is the same              */
            break;                                /* There is nothing to do                */
          if (hashtab[hashnew].coarvertlocnum != coarvertlocnum) { /* If new slot is empty */
#ifdef SCOTCH_DEBUG_DGRAPH2
            if ((hashnew > hashnum) && (hashnew < hashnnd)) { /* If vertex is not moved either before its old position or after the end of the segment */
              errorPrint ("dgraphQuotientHashResize: internal error");
              return (1);
            }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
            hashtab[hashnew] = hashtab[hashnum];  /* Copy data to new slot */
            hashtab[hashnum].coarvertlocnum = ~0; /* Make old slot empty   */
            break;
          }
        }
      }
    }
    hashnnd = hashbas;                            /* End of second segment to consider is start of first one    */
    hashbas = 0;                                  /* Start of second segment is beginning of array              */
  }                                               /* After second segment, hashsta = hashend = 0 and loop stops */

  *hashtabptr = hashtab;
  *hashmaxptr = hashmax;
  *hashmskptr = hashmsk;

  return (0);
}

/******************************************/
/*                                        */
/* The distributed quotienting routine    */
/*                                        */
/******************************************/

/* This routine builds a distributed graph
** from the distributed fine graph topology
** and a user-provided fine to quotient
** array.
** Each local fine vertex is sent to the
** process which owns its coarse vertex, as
** a record made of: the coarse vertex index,
** the number of coarse neighbors of the fine
** vertex, the load of the fine vertex (if
** any), and, for each such coarse neighbor,
** its index and the load of the fine edge
** (if any).
** Every coarse vertex must receive at
** least one fine vertex. This is checked
** by the owner of each coarse vertex, at no
** extra communication cost, the error being
** propagated by the collective of
** dgraphBuild2().
** It returns:
** - 0  : if the graph has been coarsened.
** - 1  : on error.
*/

int
dgraphQuotient (
Dgraph * restrict const       finegrafptr,        /*+ Graph to coarsen                                       +*/
Dgraph * restrict const       coargrafptr,        /*+ Quotient graph to build                                +*/
const Gnum * const            coargsttab,         /*+ Pointer to un-based user-provided fine-to-coarse array +*/
const Gnum                    coarvertnbr,        /*+ User-provided number of coarse vertices                +*/
Context * restrict const      contptr)
{
  const Gnum * restrict         coargsttax;
  int * restrict                fineprocloctax;   /* Array of process destinations of local vertices     */
  Gnum                          finevertlocnum;
  Gnum                          fineedgelocnum;
  Gnum                          coarvertlocnum;
  Gnum                          coaredgelocnum;
  Gnum                          coarvertglbnum;
  Gnum                          coarvertlocfil;   /* Number of local non-empty coarse vertices           */
  Gnum                          coarvelolocsum;   /* Sum of local coarse vertex loads                    */
  Gnum                          coardegrlocmax;   /* Maximum local coarse degree                         */
  Gnum                          coarhashnbr;      /* Number of edges in hash table                       */
  Gnum                          coarhashmsk;      /* Hash table mask                                     */
  Gnum                          coarhashsiz;      /* Hash table size                                     */
  Gnum                          coarhashmax;      /* Hash table maximum number of edges                  */
  DGraphQuotientHash * restrict coarhashtab;      /* End vertex hash table                               */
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
  Gnum                          dstvertlocadj;
  Gnum                          dstvertlocnbr;
  Gnum                          dstvertlocnum;
  Gnum                          dstedgelocnbr;
  Cnum                          dstvertloctmp;    /* Vertex and edge numbers, as (Cnum)s                 */
  Cnum                          dstedgeloctmp;
  Gnum * restrict               dstdatidxloctab;  /* Index of data of each received fine vertex          */
  Gnum * restrict               frstloctax;       /* First received fine vertex per coarse vertex        */
  Gnum * restrict               nextloctab;       /* Next received fine vertex in coarse vertex list     */
  int                           cheklocval;
  int                           chekglbval;
  int                           procnum;

  const int                     procglbnbr     = finegrafptr->procglbnbr;
  const int                     proclocnum     = finegrafptr->proclocnum;
  const Gnum                    baseval        = finegrafptr->baseval;
  const Gnum * restrict const   fineveloloctax = finegrafptr->veloloctax;
  const Gnum * restrict const   fineedloloctax = finegrafptr->edloloctax;

  coargrafptr->flagval   |= (DGRAPHFREEALL ^ DGRAPHFREECOMM) | DGRAPHVERTGROUP | DGRAPHEDGEGROUP;
  coargrafptr->baseval    = baseval;
  coargrafptr->vertglbnbr = coarvertnbr;
  coargrafptr->vertlocnbr = DATASIZE (coarvertnbr, procglbnbr, proclocnum); /* Spread coarse vertices evenly */
  coargrafptr->vertlocnnd = coargrafptr->vertlocnbr + baseval;
  coargrafptr->proclocnum = proclocnum;

  if (dgraphHaloSync (finegrafptr, (byte *) coargsttab, GNUM_MPI) != 0) { /* Share coarse vertex indices */
    errorPrint ("dgraphQuotient: cannot propagate coarse vertex indices");
    return (1);
  }
  coargsttax = coargsttab - baseval;              /* Array is restricted after halo */

  cheklocval     = 1;                             /* Assume an error */
  dsndcnttab     = NULL;
  fineprocloctax = NULL;
  nextloctab     = NULL;
  coarhashtab    = NULL;

  if (memAllocGroup ((void **) (void *)
                     &coargrafptr->vertloctax, (size_t) ((coargrafptr->vertlocnbr + 1) * sizeof (Gnum)), /* Create compact array */
                     &coargrafptr->veloloctax, (size_t) ((coargrafptr->vertlocnbr)     * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphQuotient: out of memory (1)");
    goto fail1;                                   /* Coarse graph arrays are still NULL */
  }
  coargrafptr->vertloctax -= baseval;
  coargrafptr->vendloctax  = coargrafptr->vertloctax + 1;
  coargrafptr->veloloctax -= baseval;

  if (memAllocGroup ((void **) (void *)           /* Allocate distributed graph private data */
                     &coargrafptr->procdsptab, (size_t) ((procglbnbr + 1) * sizeof (Cnum)),
                     &coargrafptr->procvrttab, (size_t) ((procglbnbr + 1) * sizeof (Cnum)),
                     &coargrafptr->proccnttab, (size_t) (procglbnbr       * sizeof (Cnum)),
                     &coargrafptr->procngbtab, (size_t) (procglbnbr       * sizeof (int)),
                     &coargrafptr->procrcvtab, (size_t) (procglbnbr       * sizeof (Cnum)),
                     &coargrafptr->procsndtab, (size_t) (procglbnbr       * sizeof (Cnum)), NULL) == NULL) {
    errorPrint ("dgraphQuotient: out of memory (2)");
    goto fail1;
  }

  coargrafptr->procvrttab[0] = baseval;
  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    coargrafptr->procvrttab[procnum + 1] = DATASCAN (coarvertnbr, procglbnbr, procnum + 1) + baseval;
    coargrafptr->proccnttab[procnum] = coargrafptr->procvrttab[procnum + 1] - coargrafptr->procvrttab[procnum];
  }

  if ((memAllocGroup ((void **) (void *)
                      &dsndcnttab, (size_t) ((procglbnbr * 2) * sizeof (Cnum)),
                      &drcvcnttab, (size_t) ((procglbnbr * 2) * sizeof (Cnum)), NULL) == NULL) ||
      ((fineprocloctax = memAlloc (finegrafptr->vertlocnbr * sizeof (int))) == NULL)) {
    errorPrint ("dgraphQuotient: out of memory (3)");
    goto fail1;
  }
  memSet (dsndcnttab, 0, procglbnbr * 2 * sizeof (Cnum)); /* Some process might not send data to some other processes */
  fineprocloctax -= baseval;

  for (finevertlocnum = baseval; finevertlocnum < finegrafptr->vertlocnnd; finevertlocnum ++) { /* Count data to send to each process */
    int                 procmin;
    int                 procmax;

    coarvertglbnum = coargsttax[finevertlocnum];
    if ((coarvertglbnum < baseval) || (coarvertglbnum >= (coarvertnbr + baseval))) {
      errorPrint ("dgraphQuotient: invalid coarse vertex index");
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

    dsndcnttab[2 * procmin] ++;                   /* One more vertex */
    for (fineedgelocnum = finegrafptr->vertloctax[finevertlocnum];
         fineedgelocnum < finegrafptr->vendloctax[finevertlocnum]; fineedgelocnum ++) {
      if (coargsttax[finegrafptr->edgegsttax[fineedgelocnum]] != coarvertglbnum)
        dsndcnttab[2 * procmin + 1] ++;           /* One more edge */
    }
  }

  cheklocval = 0;                                 /* Everything went well */
fail1:
#ifdef SCOTCH_DEBUG_DGRAPH2
  if (MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, finegrafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphQuotient: communication error (1)");
    chekglbval = 1;
  }
#else /* SCOTCH_DEBUG_DGRAPH2 */
  chekglbval = cheklocval;
#endif /* SCOTCH_DEBUG_DGRAPH2 */
  if (chekglbval != 0)
    goto fail2;

  if (MPI_Alltoall (dsndcnttab, 2, CNUM_MPI,      /* Get amounts of vertex and edge data to receive */
                    drcvcnttab, 2, CNUM_MPI, finegrafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphQuotient: communication error (2)");
    goto fail2;
  }

  fledval = (fineedloloctax != NULL) ? 2 : 1;     /* Coarse end vertex, and edge load if any              */
  flveval = (fineveloloctax != NULL) ? 3 : 2;     /* Coarse vertex, coarse degree, and vertex load if any */

  dsnddsptab = coargrafptr->procrcvtab;           /* TRICK: use private arrays as temporary displacement arrays */
  drcvdsptab = coargrafptr->procsndtab;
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

  dstvertlocnbr = (Gnum) dstvertloctmp;           /* Number of received fine vertices                           */
  dstedgelocnbr = (Gnum) dstedgeloctmp;           /* Number of received fine edges, upper bound on coarse edges */
  if (memAllocGroup ((void **) (void *)
                     &coargrafptr->edgeloctax, (size_t) ((dstedgelocnbr * 2) * sizeof (Gnum)), /* "* 2" for edloloctax */
                     &dsnddattab,              (size_t) (dsnddatnbr          * sizeof (Gnum)),
                     &drcvdattab,              (size_t) (drcvdatnbr          * sizeof (Gnum)), NULL) == NULL) { /* TRICK: freed when edge array is shrunk */
    errorPrint ("dgraphQuotient: out of memory (4)");
    cheklocval = 1;
  }
#ifdef SCOTCH_DEBUG_DGRAPH2
  if (MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, finegrafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphQuotient: communication error (3)");
    chekglbval = 1;
  }
#else /* SCOTCH_DEBUG_DGRAPH2 */
  chekglbval = cheklocval;
#endif /* SCOTCH_DEBUG_DGRAPH2 */
  if (chekglbval != 0)
    goto fail2;
  coargrafptr->edgeloctax -= baseval;
  coargrafptr->edloloctax  = coargrafptr->edgeloctax + dstedgelocnbr;

  for (finevertlocnum = baseval; finevertlocnum < finegrafptr->vertlocnnd; finevertlocnum ++) { /* Record data to send */
    Gnum                fineedgelocnnd;
    Cnum                dsnddegidx;               /* Index of degree slot */
    Gnum                coardegrval;
    int                 procngbnum;

    procngbnum     = fineprocloctax[finevertlocnum]; /* Retrieve destination process number */
    dsnddatidx     = dsnddsptab[procngbnum];
    coarvertglbnum = coargsttax[finevertlocnum];

    dsnddattab[dsnddatidx ++] = coarvertglbnum;   /* Record coarse vertex number */
    dsnddegidx = dsnddatidx ++;                   /* Degree will be set later    */
    if (fineveloloctax != NULL)
      dsnddattab[dsnddatidx ++] = fineveloloctax[finevertlocnum]; /* Record vertex load if needed */

    for (fineedgelocnum = finegrafptr->vertloctax[finevertlocnum], fineedgelocnnd = finegrafptr->vendloctax[finevertlocnum], coardegrval = 0;
         fineedgelocnum < fineedgelocnnd; fineedgelocnum ++) {
      Gnum                coarvertend;

      coarvertend = coargsttax[finegrafptr->edgegsttax[fineedgelocnum]];
      if (coarvertend != coarvertglbnum) {        /* If edge is not collapsed */
        dsnddattab[dsnddatidx ++] = coarvertend;  /* Record coarse end vertex */
        if (fineedloloctax != NULL)
          dsnddattab[dsnddatidx ++] = fineedloloctax[fineedgelocnum]; /* Record edge load if needed */
        coardegrval ++;
      }
    }
    dsnddattab[dsnddegidx] = coardegrval;         /* Record number of coarse neighbors */
    dsnddsptab[procngbnum] = dsnddatidx;
  }
  memFree (fineprocloctax + baseval);             /* Free array of destination processes */
  fineprocloctax = NULL;

  for (procnum = 0, dsnddatidx = 0;               /* Recompute dsnddsptab */
       procnum < procglbnbr; procnum ++) {
    dsnddsptab[procnum] = dsnddatidx;
    dsnddatidx += dsndcnttab[procnum];
  }

  if (commAlltoallv (dsnddattab, dsndcnttab, dsnddsptab, GNUM_MPI, /* Exchange graph data */
                     drcvdattab, drcvcnttab, drcvdsptab, GNUM_MPI, finegrafptr->proccomm) != MPI_SUCCESS) {
    errorPrint ("dgraphQuotient: communication error (4)");
    goto fail2;
  }
  memFree (dsndcnttab);                           /* Free group leader of count arrays */
  dsndcnttab = NULL;

  coarvelolocsum = 0;
  coardegrlocmax = 0;
  coaredgelocnum = baseval;

  if (memAllocGroup ((void **) (void *)
                     &nextloctab,      (size_t) (dstvertlocnbr           * sizeof (Gnum)),
                     &dstdatidxloctab, (size_t) (dstvertlocnbr           * sizeof (Gnum)),
                     &frstloctax,      (size_t) (coargrafptr->vertlocnbr * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("dgraphQuotient: out of memory (5)");
    goto fail3;                                   /* Error will be propagated by dgraphBuild2 */
  }
  memSet (frstloctax, ~0, coargrafptr->vertlocnbr * sizeof (Gnum));
  frstloctax -= baseval;

  for (coarhashsiz = 32; coarhashsiz < finegrafptr->degrglbmax; coarhashsiz <<= 1) ; /* Compute size of hash table */
  coarhashsiz <<= 1;                              /* Hash table will be filled at most to 1/4 of its capacity      */
  if ((coarhashtab = memAlloc (coarhashsiz * sizeof (DGraphQuotientHash))) == NULL) { /* Allocate hash table       */
    errorPrint ("dgraphQuotient: out of memory (6)");
    goto fail3;
  }
  memSet (coarhashtab, ~0, coarhashsiz * sizeof (DGraphQuotientHash)); /* Initialize hash table */

  dstvertlocadj = coargrafptr->procvrttab[proclocnum] - baseval;
  for (dstvertlocnum = 0, drcvdatidx = 0, coarvertlocfil = 0; drcvdatidx < drcvdatnbr; dstvertlocnum ++) { /* Chain received fine vertices per coarse vertex */
    Gnum                dstdegrval;

    coarvertlocnum = drcvdattab[drcvdatidx ++] - dstvertlocadj; /* Get local coarse vertex index */
#ifdef SCOTCH_DEBUG_DGRAPH2
    if ((coarvertlocnum < baseval) || (coarvertlocnum >= coargrafptr->vertlocnnd)) {
      errorPrint ("dgraphQuotient: internal error (1)");
      goto fail3;
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    dstdatidxloctab[dstvertlocnum] = drcvdatidx;  /* Record position of degree */
    dstdegrval = drcvdattab[drcvdatidx];

    if (frstloctax[coarvertlocnum] == ~0)         /* If first fine vertex received for this coarse vertex */
      coarvertlocfil ++;
    nextloctab[dstvertlocnum]  = frstloctax[coarvertlocnum]; /* Link fine vertex to coarse vertex list */
    frstloctax[coarvertlocnum] = dstvertlocnum;

    drcvdatidx += (flveval - 1) + dstdegrval * fledval; /* Skip to next fine vertex record */
  }
  if (coarvertlocfil != coargrafptr->vertlocnbr) { /* If some local coarse vertex is empty */
    for (coarvertlocnum = baseval; frstloctax[coarvertlocnum] != ~0; coarvertlocnum ++) ;
    errorPrint ("dgraphQuotient: empty coarse vertex (" GNUMSTRING ")", coarvertlocnum + dstvertlocadj);
    goto fail3;                                   /* Error will be propagated by dgraphBuild2 */
  }

  coarhashmsk = coarhashsiz - 1;
  coarhashmax = coarhashsiz >> 2;                 /* Use hash table at 1/4 of its capacity */
  for (coarvertlocnum = baseval; coarvertlocnum < coargrafptr->vertlocnnd; coarvertlocnum ++) {
    Gnum                coarveloval;              /* Load of coarse vertex   */
    Gnum                coaredgetmp;              /* Start of edge sub-array */

    coargrafptr->vertloctax[coarvertlocnum] =     /* Set vertex edge index */
    coaredgetmp = coaredgelocnum;
    coarveloval = 0;
    coarhashnbr = 0;                              /* Start from scratch in the hash table */

    for (dstvertlocnum = frstloctax[coarvertlocnum]; /* For all received fine vertices */
         dstvertlocnum != ~0; dstvertlocnum = nextloctab[dstvertlocnum]) {
      Cnum                drcvdatnnd;

      drcvdatidx  = dstdatidxloctab[dstvertlocnum];
      drcvdatnnd  = drcvdatidx + 1 + drcvdattab[drcvdatidx] * fledval + (flveval - 2); /* End of fine vertex record */
      drcvdatidx ++;                              /* Skip degree */
      coarveloval += (fineveloloctax != NULL) ? drcvdattab[drcvdatidx ++] : 1;

      while (drcvdatidx < drcvdatnnd) {           /* For all coarse neighbors of fine vertex           */
        Gnum                coarvertend;          /* Number of coarse vertex which is end of fine edge */
        Gnum                coaredloval;
        Gnum                hashnum;

        coarvertend = drcvdattab[drcvdatidx ++];
        coaredloval = (fineedloloctax != NULL) ? drcvdattab[drcvdatidx ++] : 1;
        for (hashnum = (coarvertend * DGRAPHQUOTIENTHASHPRIME) & coarhashmsk; ; hashnum = (hashnum + 1) & coarhashmsk) {
          if (coarhashtab[hashnum].coarvertlocnum != coarvertlocnum) { /* If slot unused in this pass */
            coarhashtab[hashnum].coarvertlocnum = coarvertlocnum; /* Mark it in reference array       */
            coarhashtab[hashnum].coarvertlocend = coarvertend;
            coarhashtab[hashnum].coaredgelocnum = coaredgelocnum;
            coargrafptr->edgeloctax[coaredgelocnum] = coarvertend; /* One more edge created */
            coargrafptr->edloloctax[coaredgelocnum] = coaredloval;
            coaredgelocnum ++;

            if (++ coarhashnbr > coarhashmax) {   /* Table should not be filled-in to capacity */
              if (dgraphQuotientHashResize (&coarhashtab, &coarhashmax, &coarhashmsk, coarvertlocnum) != 0) {
                errorPrint ("dgraphQuotient: out of memory (7)");
                goto fail3;
              }
            }
            break;                                /* Give up hashing */
          }
          if (coarhashtab[hashnum].coarvertlocend == coarvertend) { /* If coarse edge already exists */
            coargrafptr->edloloctax[coarhashtab[hashnum].coaredgelocnum] += coaredloval;
            break;                                /* Give up hashing */
          }
        }
      }
    }

    coargrafptr->veloloctax[coarvertlocnum] = coarveloval; /* Set coarse vertex load      */
    coarvelolocsum += coarveloval;
    coaredgetmp = coaredgelocnum - coaredgetmp;   /* Compute degree of current vertex */
    if (coardegrlocmax < coaredgetmp)
      coardegrlocmax = coaredgetmp;
  }
  coargrafptr->vertloctax[coargrafptr->vertlocnnd] = coaredgelocnum; /* Mark end of compact edge array */

  coargrafptr->edgelocnbr =
  coargrafptr->edgelocsiz = coaredgelocnum - baseval; /* Array is compact                           */
  if (coargrafptr->edgelocnbr > 0) {              /* If edge array can be shrunk                    */
    Gnum *              coaredgeloctab;           /* TRICK: also frees send and receive data arrays */

    memMov (coargrafptr->edgeloctax + coaredgelocnum, /* Compact edge load array right after edge array */
            coargrafptr->edloloctax + baseval,
            coargrafptr->edgelocnbr * sizeof (Gnum));
    if ((coaredgeloctab = memRealloc (coargrafptr->edgeloctax + baseval, coargrafptr->edgelocnbr * 2 * sizeof (Gnum))) != NULL) /* Shrinking should never fail */
      coargrafptr->edgeloctax = coaredgeloctab - baseval;
    coargrafptr->edloloctax = coargrafptr->edgeloctax + coargrafptr->edgelocnbr;
  }

  memFree (nextloctab);                           /* Free group leader */
  nextloctab = NULL;
  memFree (coarhashtab);
  coarhashtab = NULL;

  if (dgraphBuild2 (coargrafptr, baseval, coargrafptr->vertlocnbr, coargrafptr->vertlocnbr,
                    coargrafptr->vertloctax, coargrafptr->vendloctax, coargrafptr->veloloctax, coarvelolocsum, NULL, NULL,
                    coargrafptr->edgelocnbr, coargrafptr->edgelocsiz, coargrafptr->edgeloctax, NULL, coargrafptr->edloloctax,
                    coardegrlocmax) != 0) {       /* Collective, may also carry errors of other processes */
    errorPrint ("dgraphQuotient: cannot build quotient graph");
    goto fail2;
  }

#ifdef SCOTCH_DEBUG_DGRAPH2
  if (dgraphCheck (coargrafptr) != 0) {           /* Check graph consistency */
    errorPrint ("dgraphQuotient: inconsistent graph data");
    dgraphFree (coargrafptr);
    return (1);
  }
#endif /* SCOTCH_DEBUG_DGRAPH2 */

  return (0);

fail3:                                            /* Local error after data exchange: propagate it through the collective of dgraphBuild2 */
  dgraphBuild2 (coargrafptr, baseval, -1, -1, NULL, NULL, NULL, 0, NULL, NULL, 0, 0, NULL, NULL, NULL, 0);
fail2:
  if (nextloctab != NULL)
    memFree (nextloctab);                         /* Free group leader */
  if (coarhashtab != NULL)
    memFree (coarhashtab);
  if (fineprocloctax != NULL)
    memFree (fineprocloctax + baseval);
  if (dsndcnttab != NULL)
    memFree (dsndcnttab);                         /* Free group leader */
  dgraphFree (coargrafptr);

  return (1);
}
