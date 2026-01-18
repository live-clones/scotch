/* Copyright 2001,2004,2006,2009,2012,2015,2018,2025,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : graph_quotient_edge.c                   **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                Xavier MULLER                           **/
/**                                                        **/
/**   FUNCTION   : This commodity file contains the edge   **/
/**                arrays building subroutine which is     **/
/**                duplicated, with minor modifications,   **/
/**                into graph_quotient.c and               **/
/**                graph_coarsen.c                         **/
/**                                                        **/
/**   DATES      : # Version 4.0  : from : 17 dec 2001     **/
/**                                 to   : 25 feb 2004     **/
/**                # Version 5.0  : from : 13 dec 2006     **/
/**                                 to   : 14 dec 2006     **/
/**                # Version 5.1  : from : 30 oct 2009     **/
/**                                 to   : 30 oct 2009     **/
/**                # Version 6.0  : from : 28 oct 2012     **/
/**                                 to   : 28 feb 2015     **/
/**                # Version 7.0  : from : 28 jul 2018     **/
/**                                 to   : 28 oct 2025     **/
/**                # Version 7.1  : from : 24 jan 2025     **/
/**                                 to   : 18 jan 2026     **/
/**                                                        **/
/**   NOTES      : # This code directly derives from that  **/
/**                  of "graph_coarsen_edge.c", which has  **/
/**                  been factorized.                      **/
/**                                                        **/
/************************************************************/

static
int
GRAPHQUOTIENTEDGENAME (
const GRAPHQUOTIENTDATA * restrict const  coarptr, /* The coarptr structure is constant during all of this process */
GRAPHQUOTIENTTHREAD * restrict const      thrdptr)
{
  Gnum                coarvertnnd;
  Gnum                coarvertnum;
  Gnum                coaredgenum;
#ifndef GRAPHQUOTIENTEDGECOUNT
  Gnum                coaredloadj;                /* Edge load sum adjust with respect to fine graph edge load sum */
  Gnum                coardegrmax;
#endif /* GRAPHQUOTIENTEDGECOUNT */

  const Graph * restrict const      finegrafptr = coarptr->finegrafptr;
  const Gnum * restrict const       fineverttax = finegrafptr->verttax;
  const Gnum * restrict const       finevendtax = finegrafptr->vendtax;
  const Gnum * restrict const       fineedgetax = finegrafptr->edgetax;
#ifdef GRAPHQUOTIENTEDLOTAB
  const Gnum * restrict const       fineedlotax = finegrafptr->edlotax;
#endif /* GRAPHQUOTIENTEDLOTAB */
#ifndef GRAPHQUOTIENTEDGECOUNT
  const Gnum * restrict const       finevelotax = finegrafptr->velotax;
  const Graph * restrict const      coargrafptr = coarptr->coargrafptr;
  Gnum * restrict const             coarverttax = coargrafptr->verttax;
  Gnum * restrict const             coarvelotax = coargrafptr->velotax;
  Gnum * restrict const             coaredgetax = coargrafptr->edgetax;
  Gnum * restrict const             coaredlotax = coargrafptr->edlotax;
#endif /* GRAPHCOARSENEDGECOUNT */
  GraphQuotientHash * restrict      coarhashtab = thrdptr->coarhashtab; /* Hash table is thread-dependent for memory locality */

  GRAPHQUOTIENTITERDECL                           /* Variable declarations for iteration over fine vertices */

#ifndef GRAPHQUOTIENTEDGECOUNT
  coaredloadj = 0;
  coardegrmax = 0;
#endif /* GRAPHQUOTIENTEDGECOUNT */
  for (coarvertnum = thrdptr->coarvertbas,        /* For all local coarse vertices */
       coarvertnnd = thrdptr->coarvertnnd, coaredgenum = thrdptr->coaredgebas;
       coarvertnum < coarvertnnd; coarvertnum ++) {
    Gnum                finevertnum;

#ifndef GRAPHQUOTIENTEDGECOUNT                    /* If we do not only want to count */
    Gnum                coarveloval;              /* Load of coarse vertex           */
    Gnum                coaredgetmp;              /* Current index in edge array     */

    coarverttax[coarvertnum] =                    /* Set vertex edge index */
    coaredgetmp = coaredgenum;
    coarveloval = 0;
#endif /* GRAPHQUOTIENTEDGECOUNT */

    GRAPHQUOTIENTITERINIT                         /* For all fine edges of multinode vertices */
      Gnum                fineedgenum;

#ifndef GRAPHQUOTIENTEDGECOUNT                    /* If we do not only want to count */
      coarveloval += (finevelotax != NULL) ? finevelotax[finevertnum] : 1;
#endif /* GRAPHQUOTIENTEDGECOUNT */

      for (fineedgenum = fineverttax[finevertnum];
           fineedgenum < finevendtax[finevertnum]; fineedgenum ++) {
        Gnum                coarvertend;          /* Number of coarse vertex which is end of fine edge */
        Gnum                hashnum;

        coarvertend = finecoartax[fineedgetax[fineedgenum]];
        if (coarvertend != coarvertnum) {         /* If not end of collapsed edge */
          for (hashnum = (coarvertend * GRAPHQUOTIENTHASHPRIME) & coarhashmsk; ; hashnum = (hashnum + 1) & coarhashmsk) {
            if (coarhashtab[hashnum].coarvertnum != coarvertnum) { /* If old slot           */
              coarhashtab[hashnum].coarvertnum = coarvertnum; /* Mark it in reference array */
              coarhashtab[hashnum].coarvertend = coarvertend;
              coarhashtab[hashnum].coaredgenum = coaredgenum;
#ifndef GRAPHQUOTIENTEDGECOUNT                    /* If we do not only want to count */
              coaredgetax[coaredgenum] = coarvertend; /* One more edge created       */
#ifdef GRAPHQUOTIENTEDLOTAB
              coaredlotax[coaredgenum] = fineedlotax[fineedgenum];
#else /* GRAPHQUOTIENTEDLOTAB */
              coaredlotax[coaredgenum] = 1;
#endif /* GRAPHQUOTIENTEDLOTAB */
#endif /* GRAPHQUOTIENTEDGECOUNT */
              coaredgenum ++;

              GRAPHQUOTIENTITERHADD               /* Account for addition into hash table, if variable-sized */

              break;                              /* Give up hashing */
            }
            if (coarhashtab[hashnum].coarvertend == coarvertend) { /* If coarse edge already exists */
#ifndef GRAPHQUOTIENTEDGECOUNT
#ifdef GRAPHQUOTIENTEDLOTAB
              coaredlotax[coarhashtab[hashnum].coaredgenum] += fineedlotax[fineedgenum]; /* Accumulate edge load */
#else /* GRAPHQUOTIENTEDLOTAB */
              coaredlotax[coarhashtab[hashnum].coaredgenum] ++;
#endif /* GRAPHQUOTIENTEDLOTAB */
#endif /* GRAPHQUOTIENTEDGECOUNT */
              break;                              /* Give up hashing */
            }
          }
        }
#ifndef GRAPHQUOTIENTEDGECOUNT
        else {
#ifdef GRAPHQUOTIENTEDLOTAB
          coaredloadj -= fineedlotax[fineedgenum];
#else /* GRAPHQUOTIENTEDLOTAB */
          coaredloadj --;
#endif /* GRAPHQUOTIENTEDLOTAB */
        }
#endif /* GRAPHQUOTIENTEDGECOUNT */
      }
    GRAPHQUOTIENTITERNEXT                         /* Skip to next quotiented vertex */

#ifndef GRAPHQUOTIENTEDGECOUNT                    /* If we do not only want to count  */
    coarvelotax[coarvertnum] = coarveloval;       /* Create coarse vertex load array  */
    coaredgetmp = coaredgenum - coaredgetmp;      /* Compute degree of current vertex */
    if (coardegrmax < coaredgetmp)
      coardegrmax = coaredgetmp;
#ifndef GRAPHQUOTIENTNOTHREAD
    if ((coarptr->flagval & GRAPHQUOTIENTNOCOMPACT) != 0) /* In all cases except for non-compact, multi-threaded graphs */
      coargrafptr->vendtax[coarvertnum] = coaredgenum;
#endif /* GRAPHQUOTIENTNOTHREAD */
#endif /* GRAPHQUOTIENTEDGECOUNT */
  }                                               /* End of (local) edge array not marked since will be done by next or main thread */

  thrdptr->coaredgebas = coaredgenum;             /* Record counted number of edges  */
#ifndef GRAPHQUOTIENTEDGECOUNT
  thrdptr->coaredloadj = coaredloadj;
  thrdptr->coardegrmax = coardegrmax;
#endif /* GRAPHQUOTIENTEDGECOUNT */

  return (0);
}
