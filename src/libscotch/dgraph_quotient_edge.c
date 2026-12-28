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
/**   NAME       : dgraph_quotient_edge.c                  **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module contains the edge merging   **/
/**                subroutine of the distributed           **/
/**                quotienting routine. It is compiled     **/
/**                into "dgraph_quotient.c" under several  **/
/**                variants, depending on the presence of  **/
/**                fine edge loads, on the building of     **/
/**                coarse edge loads, and on the presence  **/
/**                of a part array.                        **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 dec 2026     **/
/**                                 to   : 30 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This code derives from that of        **/
/**                  "graph_quotient_edge.c".              **/
/**                                                        **/
/**                # The macros that tune its compilation  **/
/**                  are:                                  **/
/**                  - DGRAPHQUOTIENTEDGENAME : name of    **/
/**                    the routine;                        **/
/**                  - DGRAPHQUOTIENTEDLOTAB : set if      **/
/**                    fine edge loads are summed into     **/
/**                    coarse edge loads. Else, coarse     **/
/**                    edge loads count the fine edges     **/
/**                    they merge;                         **/
/**                  - DGRAPHQUOTIENTEDLONONE : set if no  **/
/**                    coarse edge loads are built;        **/
/**                  - DGRAPHQUOTIENTPARTTAB : set if the  **/
/**                    edges of local fine vertices whose  **/
/**                    ends belong to different parts are  **/
/**                    dropped. Records of received fine   **/
/**                    vertices are already filtered.      **/
/**                                                        **/
/************************************************************/

#ifdef DGRAPHQUOTIENTEDLONONE
#define DGRAPHQUOTIENTEDGELOADSET(e,l)
#define DGRAPHQUOTIENTEDGELOADADD(e,l)
#else /* DGRAPHQUOTIENTEDLONONE */
#define DGRAPHQUOTIENTEDGELOADSET(e,l)  coaredloloctax[e]  = (l);
#define DGRAPHQUOTIENTEDGELOADADD(e,l)  coaredloloctax[e] += (l);
#endif /* DGRAPHQUOTIENTEDLONONE */

#define DGRAPHQUOTIENTEDGEHASHADD(v,l,n)                                                                              \
    {                                                                                                                 \
      Gnum                hashnum;                                                                                    \
                                                                                                                      \
      for (hashnum = ((v) * DGRAPHQUOTIENTHASHPRIME) & coarhashmsk; ; hashnum = (hashnum + 1) & coarhashmsk) {        \
        if (coarhashtab[hashnum].vertlocnum != coarvertlocnum) { /* If slot unused for this coarse vertex */          \
          coarhashtab[hashnum].vertlocnum = coarvertlocnum; /* Mark it in reference array                 */          \
          coarhashtab[hashnum].vertlocend = (v);                                                                      \
          coarhashtab[hashnum].edgelocnum = coaredgelocnum;                                                           \
          coaredgeloctax[coaredgelocnum] = (v);   /* One more edge created */                                         \
          DGRAPHQUOTIENTEDGELOADSET (coaredgelocnum, l)                                                               \
          coaredgelocnum ++;                                                                                          \
          if (++ coarhashnbr > coarhashmax) {     /* Table should not be filled-in to capacity */                     \
            if (dgraphQuotientHashResize (&coarhashtab, &coarhashmax, &coarhashmsk, coarvertlocnum) != 0) {           \
              errorPrint (STRINGIFY (DGRAPHQUOTIENTEDGENAME) ": cannot resize hash table " n);                        \
              thrdptr->hashtab = coarhashtab; /* Current table, which has to be freed */                              \
              return (1);                                                                                             \
            }                                                                                                         \
          }                                                                                                           \
          break;                                  /* Give up hashing */                                               \
        }                                                                                                             \
        if (coarhashtab[hashnum].vertlocend == (v)) { /* If coarse edge already exists */                             \
          DGRAPHQUOTIENTEDGELOADADD (coarhashtab[hashnum].edgelocnum, l) /* Accumulate edge load */                   \
          break;                                  /* Give up hashing */                                               \
        }                                                                                                             \
      }                                                                                                               \
    }

/* This routine builds the edge arrays of the
** coarse vertices of the range of the given
** thread, by merging the edges of all the
** fine vertices of every coarse vertex, be
** they local or received from other processes.
** Edges are written from the start index of
** the edge sub-array of the thread.
** It returns:
** - 0   : if adjacencies have been processed.
** - !0  : on error.
*/

static
int
DGRAPHQUOTIENTEDGENAME (
const DgraphQuotientData * restrict const quotptr,
DgraphQuotientThread * restrict const     thrdptr)
{
  DgraphQuotientHash * restrict coarhashtab;      /* Local hash table, which may be resized     */
  Gnum                          coarhashmax;      /* Maximum number of edges in hash table      */
  Gnum                          coarhashmsk;      /* Hash table mask                            */
  Gnum                          coarvertlocnum;
  Gnum                          coarvertlocnnd;
  Gnum                          coaredgelocnum;
  Gnum                          coarvelolocsum;   /* Sum of loads of coarse vertices of range   */
  Gnum                          coardegrlocmax;   /* Maximum degree of coarse vertices of range */

  const Dgraph * restrict const finegrafptr    = quotptr->finegrafptr;
  const Gnum * restrict const   finevertloctax = finegrafptr->vertloctax;
  const Gnum * restrict const   finevendloctax = finegrafptr->vendloctax;
  const Gnum * restrict const   fineveloloctax = finegrafptr->veloloctax;
  const Gnum * restrict const   fineedgegsttax = finegrafptr->edgegsttax;
#ifdef DGRAPHQUOTIENTEDLOTAB
  const Gnum * restrict const   fineedloloctax = finegrafptr->edloloctax;
#endif /* DGRAPHQUOTIENTEDLOTAB */
#ifdef DGRAPHQUOTIENTPARTTAB
  const Gnum * restrict const   partgsttax     = quotptr->partgsttax;
#endif /* DGRAPHQUOTIENTPARTTAB */
  const Gnum * restrict const   coargsttax     = quotptr->coargsttax;
  const Gnum * restrict const   coarvrefloctax = quotptr->coarvrefloctax;
  const Gnum * restrict const   finevrefloctab = quotptr->finevrefloctab;
  const Gnum * restrict const   drcvdattab     = quotptr->drcvdattab;
  const Dgraph * restrict const coargrafptr    = quotptr->coargrafptr;
  Gnum * restrict const         coarvertloctax = coargrafptr->vertloctax;
  Gnum * restrict const         coarveloloctax = coargrafptr->veloloctax;
  Gnum * restrict const         coaredgeloctax = coargrafptr->edgeloctax;
#ifndef DGRAPHQUOTIENTEDLONONE
  Gnum * restrict const         coaredloloctax = coargrafptr->edloloctax;
#endif /* DGRAPHQUOTIENTEDLONONE */
  const Gnum                    coarvertlocadj = (Gnum) coargrafptr->procvrttab[coargrafptr->proclocnum] - coargrafptr->baseval;

  coarhashtab = thrdptr->hashtab;
  coarhashmsk = quotptr->coarhashsiz - 1;
  coarhashmax = quotptr->coarhashsiz >> 2;        /* Use hash table at 1/4 of its capacity */

  coarvelolocsum = 0;
  coardegrlocmax = 0;
  for (coarvertlocnum = thrdptr->vertlocbas, coarvertlocnnd = thrdptr->vertlocnnd,
       coaredgelocnum = thrdptr->edgelocbas; coarvertlocnum < coarvertlocnnd; coarvertlocnum ++) {
    Gnum                coarvertglbnum;
    Gnum                coarveloval;              /* Load of coarse vertex                   */
    Gnum                coaredgetmp;              /* Start index of edge sub-array of vertex */
    Gnum                coarhashnbr;              /* Number of edges in hash table           */
    Gnum                finevreflocnum;
    Gnum                finevreflocnnd;

    coarvertglbnum = coarvertlocnum + coarvertlocadj;
    coarvertloctax[coarvertlocnum] =              /* Set vertex edge index */
    coaredgetmp = coaredgelocnum;
    coarveloval = 0;
    coarhashnbr = 0;                              /* Start from scratch in the hash table */

    for (finevreflocnum = coarvrefloctax[coarvertlocnum], finevreflocnnd = coarvrefloctax[coarvertlocnum + 1];
         finevreflocnum < finevreflocnnd; finevreflocnum ++) { /* For all fine vertices of coarse vertex */
      Gnum                finevrefval;

      finevrefval = finevrefloctab[finevreflocnum];
      if (finevrefval >= 0) {                     /* If local fine vertex, read it from the fine graph */
        Gnum                fineedgelocnum;
        Gnum                fineedgelocnnd;

        if (coarveloloctax != NULL)
          coarveloval += (fineveloloctax != NULL) ? fineveloloctax[finevrefval] : 1;

        for (fineedgelocnum = finevertloctax[finevrefval], fineedgelocnnd = finevendloctax[finevrefval];
             fineedgelocnum < fineedgelocnnd; fineedgelocnum ++) {
          Gnum                finevertgstend;
          Gnum                coarvertend;

          finevertgstend = fineedgegsttax[fineedgelocnum];
#ifdef DGRAPHQUOTIENTPARTTAB
          if (partgsttax[finevertgstend] != partgsttax[finevrefval]) /* If edge across parts, drop it */
            continue;
#endif /* DGRAPHQUOTIENTPARTTAB */
          coarvertend = coargsttax[finevertgstend];
          if (coarvertend == coarvertglbnum)      /* If end of collapsed edge */
            continue;

#ifdef DGRAPHQUOTIENTEDLOTAB
          DGRAPHQUOTIENTEDGEHASHADD (coarvertend, fineedloloctax[fineedgelocnum], "(1)")
#else /* DGRAPHQUOTIENTEDLOTAB */
          DGRAPHQUOTIENTEDGEHASHADD (coarvertend, 1, "(2)")
#endif /* DGRAPHQUOTIENTEDLOTAB */
        }
      }
      else {                                      /* Fine vertex received from another process */
        Gnum                drcvdatidx;
        Gnum                finedegrval;

        drcvdatidx  = ~finevrefval;               /* Index of degree slot of record */
        finedegrval = drcvdattab[drcvdatidx ++];
        if (coarveloloctax != NULL)               /* TRICK: vertex load slot present only if loads are built */
          coarveloval += (fineveloloctax != NULL) ? drcvdattab[drcvdatidx ++] : 1;

        for ( ; finedegrval > 0; finedegrval --) { /* For all coarse neighbors of fine vertex */
          Gnum                coarvertend;

          coarvertend = drcvdattab[drcvdatidx ++];
#ifdef DGRAPHQUOTIENTEDLOTAB
          DGRAPHQUOTIENTEDGEHASHADD (coarvertend, drcvdattab[drcvdatidx], "(3)")
          drcvdatidx ++;                          /* Skip edge load */
#else /* DGRAPHQUOTIENTEDLOTAB */
          DGRAPHQUOTIENTEDGEHASHADD (coarvertend, 1, "(4)")
#endif /* DGRAPHQUOTIENTEDLOTAB */
        }
      }
    }

    if (coarveloloctax != NULL) {                 /* If coarse vertex loads are built */
      coarveloloctax[coarvertlocnum] = coarveloval;
      coarvelolocsum += coarveloval;
    }
    coaredgetmp = coaredgelocnum - coaredgetmp;   /* Compute degree of current vertex */
    if (coardegrlocmax < coaredgetmp)
      coardegrlocmax = coaredgetmp;
  }

  thrdptr->hashtab    = coarhashtab;              /* Hash table may have been resized */
  thrdptr->edgelocnbr = coaredgelocnum - thrdptr->edgelocbas;
  thrdptr->velolocsum = coarvelolocsum;
  thrdptr->degrlocmax = coardegrlocmax;

  return (0);
}

#undef DGRAPHQUOTIENTEDGEHASHADD
#undef DGRAPHQUOTIENTEDGELOADADD
#undef DGRAPHQUOTIENTEDGELOADSET
