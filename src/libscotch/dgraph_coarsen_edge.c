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
/**   NAME       : dgraph_coarsen_edge.c                   **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This commodity file contains the edge   **/
/**                arrays building subroutine which is     **/
/**                duplicated, with minor modifications,   **/
/**                into dgraph_coarsen.c.                  **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 10 dec 2026     **/
/**                                 to   : 10 dec 2026     **/
/**                                                        **/
/**   NOTES      : # Most of the code of this file has     **/
/**                  been extracted from version v7.0 of   **/
/**                  dgraph_coarsen.c.                     **/
/**                                                        **/
/************************************************************/

/* This routine merges the adjacencies of the fine
** vertices of the multinodes of a range of local
** coarse vertices, using a hash table for merging.
** The first multinode vertex is always local, while
** the second one can be either local or remote. In
** the latter case, its adjacency is read from the
** adjacency exchange receive array, and the receive
** index of its owner process is advanced accordingly.
** Depending on the way it is compiled, this routine
** either builds the coarse vertex and edge arrays,
** with or without fine edge loads, or only counts
** the coarse edges that will be created, without
** modifying any graph nor multinode data.
** On return, thrdptr->coaredgelocbas contains the
** index of the after-last coarse edge processed.
** It returns:
** - 0   : if adjacencies have been processed.
** - !0  : on error.
*/

static
int
DGRAPHCOARSENEDGENAME (
const DgraphCoarsenData * restrict const  coarptr,
DgraphCoarsenThread * restrict const      thrdptr)
{
  Gnum                coarvertlocnum;
  Gnum                coarvertlocnnd;
  Gnum                coaredgelocnum;
#ifndef DGRAPHCOARSENEDGECOUNT
  Gnum                coarvelolocsum;             /* Sum of loads of local coarse vertices    */
  Gnum                coardegrlocmax;             /* Maximum degree of local coarse vertices  */
#endif /* DGRAPHCOARSENEDGECOUNT */

  const Dgraph * restrict const             finegrafptr    = coarptr->finegrafptr;
  const Dgraph * restrict const             coargrafptr    = coarptr->coargrafptr;
  const Gnum * restrict const               vertloctax     = finegrafptr->vertloctax;
  const Gnum * restrict const               vendloctax     = finegrafptr->vendloctax;
  const Gnum * restrict const               veloloctax     = finegrafptr->veloloctax;
#if ((! defined DGRAPHCOARSENEDGECOUNT) || (defined SCOTCH_DEBUG_DGRAPH2))
  const Gnum * restrict const               edgeloctax     = finegrafptr->edgeloctax;
#endif /* ((! defined DGRAPHCOARSENEDGECOUNT) || (defined SCOTCH_DEBUG_DGRAPH2)) */
  const Gnum * restrict const               edgegsttax     = finegrafptr->edgegsttax;
#ifdef DGRAPHCOARSENEDLOTAB
  const Gnum * restrict const               edloloctax     = finegrafptr->edloloctax;
#endif /* DGRAPHCOARSENEDLOTAB */
  const Gnum                                vertlocadj     = finegrafptr->procvrttab[finegrafptr->proclocnum] - finegrafptr->baseval; /* Fine vertex local adjustment */
  const Gnum * restrict const               coargsttax     = coarptr->coargsttax;
  const int * restrict const                procgsttax     = coarptr->procgsttax;
  const Gnum * restrict const               ercvdattab     = coarptr->ercvdattab;
  Cnum * restrict const                     ercvdsptab     = thrdptr->ercvdsptab; /* Receive indices are thread-dependent */
  const Gnum                                multlocadj     = coargrafptr->procdsptab[finegrafptr->proclocnum] - finegrafptr->baseval;
#ifndef DGRAPHCOARSENEDGECOUNT
  DgraphCoarsenMulti * restrict const       multloctax     = coarptr->multloctab - finegrafptr->baseval;
  Gnum * restrict const                     coarvertloctax = coargrafptr->vertloctax;
  Gnum * restrict const                     coarveloloctax = coargrafptr->veloloctax;
  Gnum * restrict const                     coaredgeloctax = coargrafptr->edgeloctax;
  Gnum * restrict const                     coaredloloctax = coargrafptr->edloloctax;
#else /* DGRAPHCOARSENEDGECOUNT */
  const DgraphCoarsenMulti * restrict const multloctax     = coarptr->multloctab - finegrafptr->baseval; /* Multinode data are not modified when counting  */
  const int                                 ercvedlodlt    = (finegrafptr->edloloctax != NULL) ? 1 : 0; /* Size of edge load data to skip per remote edge  */
#endif /* DGRAPHCOARSENEDGECOUNT */
  DgraphCoarsenHash * restrict const        coarhashtab    = thrdptr->coarhashtab; /* Hash table is thread-dependent for memory locality */
  const Gnum                                coarhashmsk    = coarptr->coarhashmsk;

#ifndef DGRAPHCOARSENEDGECOUNT
  coarvelolocsum = 0;
  coardegrlocmax = 0;
#endif /* DGRAPHCOARSENEDGECOUNT */
  for (coarvertlocnum = thrdptr->coarvertlocbas,  /* For all local coarse vertices of the range */
       coarvertlocnnd = thrdptr->coarvertlocnnd, coaredgelocnum = thrdptr->coaredgelocbas;
       coarvertlocnum < coarvertlocnnd; coarvertlocnum ++) {
    Gnum                vertlocnum;
    int                 i;
#ifndef DGRAPHCOARSENEDGECOUNT                    /* If we do not only want to count */
    Gnum                coarvelolocval;           /* Load of coarse vertex           */
    Gnum                coaredgeloctmp;           /* Current index in edge array     */
#endif /* DGRAPHCOARSENEDGECOUNT */

    const Gnum          coarvertglbnum = coarvertlocnum + multlocadj; /* Global number of coarse vertex */

#ifndef DGRAPHCOARSENEDGECOUNT
    coarvertloctax[coarvertlocnum] =              /* Set vertex edge index */
    coaredgeloctmp = coaredgelocnum;
    coarvelolocval = 0;
#endif /* DGRAPHCOARSENEDGECOUNT */
    i = 0;
    vertlocnum = multloctax[coarvertlocnum].vertglbnum[0] - vertlocadj;
    while (1) {                                   /* Pseudo-infinite loop on both vertices of the multinode */
      Gnum                vertglbnum;
      Gnum                edgelocnum;
      Gnum                edgelocnnd;
      Gnum                degrlocval;
      Cnum                ercvidxnum;
      int                 procngbnum;

#ifndef DGRAPHCOARSENEDGECOUNT
      coarvelolocval += (veloloctax != NULL) ? veloloctax[vertlocnum] : 1;
#endif /* DGRAPHCOARSENEDGECOUNT */
      for (edgelocnum = vertloctax[vertlocnum], edgelocnnd = vendloctax[vertlocnum]; /* Loop on edges of first (and sometimes second) local mate */
           edgelocnum < edgelocnnd; edgelocnum ++) {
        Gnum                coarvertglbend;
        Gnum                coarhashnum;

        coarvertglbend = coargsttax[edgegsttax[edgelocnum]];
        if (coarvertglbend == coarvertglbnum)     /* If end of collapsed edge */
          continue;

        for (coarhashnum = (coarvertglbend * COARHASHPRIME) & coarhashmsk; ;
             coarhashnum = (coarhashnum + 1) & coarhashmsk) {
          if (coarhashtab[coarhashnum].vertorgnum != coarvertglbnum) { /* If old slot           */
            coarhashtab[coarhashnum].vertorgnum = coarvertglbnum; /* Mark it in reference array */
            coarhashtab[coarhashnum].vertendnum = coarvertglbend;
            coarhashtab[coarhashnum].edgelocnum = coaredgelocnum;
#ifndef DGRAPHCOARSENEDGECOUNT                    /* If we do not only want to count  */
            coaredgeloctax[coaredgelocnum] = coarvertglbend; /* One more edge created */
#ifdef DGRAPHCOARSENEDLOTAB
            coaredloloctax[coaredgelocnum] = edloloctax[edgelocnum];
#else /* DGRAPHCOARSENEDLOTAB */
            coaredloloctax[coaredgelocnum] = 1;
#endif /* DGRAPHCOARSENEDLOTAB */
#endif /* DGRAPHCOARSENEDGECOUNT */
            coaredgelocnum ++;
            break;                                /* Give up hashing */
          }
          if (coarhashtab[coarhashnum].vertendnum == coarvertglbend) { /* If coarse edge already exists */
#ifndef DGRAPHCOARSENEDGECOUNT
#ifdef DGRAPHCOARSENEDLOTAB
            coaredloloctax[coarhashtab[coarhashnum].edgelocnum] += edloloctax[edgelocnum]; /* Accumulate edge load */
#else /* DGRAPHCOARSENEDLOTAB */
            coaredloloctax[coarhashtab[coarhashnum].edgelocnum] ++;
#endif /* DGRAPHCOARSENEDLOTAB */
#endif /* DGRAPHCOARSENEDGECOUNT */
            break;                                /* Give up hashing */
          }
        }
      }

      if (i ++ > 0)                               /* If second local vertex has been processed, exit */
        break;

      vertglbnum = multloctax[coarvertlocnum].vertglbnum[1];

      if (vertglbnum >= 0) {                      /* If second multinode vertex is local */
        if ((vertglbnum - vertlocadj) == vertlocnum) /* If single multinode              */
          break;
        vertlocnum = (vertglbnum - vertlocadj);
        continue;
      }

      edgelocnum = -2 - vertglbnum;               /* Get edge number associated with remote second multinode vertex      */
#ifndef DGRAPHCOARSENEDGECOUNT                    /* Multinode data must be preserved if we only want to count           */
      multloctax[coarvertlocnum].vertglbnum[1] = edgeloctax[edgelocnum]; /* Set global number of second multinode vertex */
#endif /* DGRAPHCOARSENEDGECOUNT */
      procngbnum = procgsttax[edgegsttax[edgelocnum]]; /* Get number of neighbor process to which owns end vertex      */
      ercvidxnum = ercvdsptab[procngbnum];        /* Get start index of remote vertex adgacency list                   */
#ifdef SCOTCH_DEBUG_DGRAPH2
      if (ercvidxnum < 0) {                       /* If we attempt to read an adjacency that has not been sent */
        errorPrint (STRINGIFY (DGRAPHCOARSENEDGENAME) ": internal error (1)");
        return (1);
      }
      if (ercvdattab[ercvidxnum ++] != edgeloctax[edgelocnum]) { /* If we are not reading the proper adjacency data */
        errorPrint (STRINGIFY (DGRAPHCOARSENEDGENAME) ": internal error (2)");
        return (1);
      }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
      degrlocval = ercvdattab[ercvidxnum ++];     /* Read vertex degree */
#ifndef DGRAPHCOARSENEDGECOUNT
      coarvelolocval += (veloloctax != NULL) ? ercvdattab[ercvidxnum ++] : 1; /* Read vertex load if any */
#else /* DGRAPHCOARSENEDGECOUNT */
      if (veloloctax != NULL)                     /* Skip vertex load if any */
        ercvidxnum ++;
#endif /* DGRAPHCOARSENEDGECOUNT */

      while (degrlocval -- > 0) {                 /* For all edges */
        Gnum                coarvertglbend;
#ifdef DGRAPHCOARSENEDLOTAB
        Gnum                edlolocval;
#endif /* DGRAPHCOARSENEDLOTAB */
        Gnum                coarhashnum;

        coarvertglbend = ercvdattab[ercvidxnum ++]; /* Get coarse end vertex number */
#ifdef DGRAPHCOARSENEDLOTAB
        edlolocval = ercvdattab[ercvidxnum ++];   /* Read edge load */
#endif /* DGRAPHCOARSENEDLOTAB */
#ifdef DGRAPHCOARSENEDGECOUNT
        ercvidxnum += ercvedlodlt;                /* Skip edge load if any */
#endif /* DGRAPHCOARSENEDGECOUNT */
        if (coarvertglbend == coarvertglbnum)     /* If loop coarse edge, skip it */
          continue;

        for (coarhashnum = (coarvertglbend * COARHASHPRIME) & coarhashmsk; ;
             coarhashnum = (coarhashnum + 1) & coarhashmsk) {
          if (coarhashtab[coarhashnum].vertorgnum != coarvertglbnum) { /* If old slot           */
            coarhashtab[coarhashnum].vertorgnum = coarvertglbnum; /* Mark it in reference array */
            coarhashtab[coarhashnum].vertendnum = coarvertglbend;
            coarhashtab[coarhashnum].edgelocnum = coaredgelocnum;
#ifndef DGRAPHCOARSENEDGECOUNT                    /* If we do not only want to count  */
            coaredgeloctax[coaredgelocnum] = coarvertglbend; /* One more edge created */
#ifdef DGRAPHCOARSENEDLOTAB
            coaredloloctax[coaredgelocnum] = edlolocval;
#else /* DGRAPHCOARSENEDLOTAB */
            coaredloloctax[coaredgelocnum] = 1;
#endif /* DGRAPHCOARSENEDLOTAB */
#endif /* DGRAPHCOARSENEDGECOUNT */
            coaredgelocnum ++;
            break;                                /* Give up hashing */
          }
          if (coarhashtab[coarhashnum].vertendnum == coarvertglbend) { /* If coarse edge already exists */
#ifndef DGRAPHCOARSENEDGECOUNT
#ifdef DGRAPHCOARSENEDLOTAB
            coaredloloctax[coarhashtab[coarhashnum].edgelocnum] += edlolocval; /* Accumulate edge load */
#else /* DGRAPHCOARSENEDLOTAB */
            coaredloloctax[coarhashtab[coarhashnum].edgelocnum] ++;
#endif /* DGRAPHCOARSENEDLOTAB */
#endif /* DGRAPHCOARSENEDGECOUNT */
            break;                                /* Give up hashing */
          }
        }
      }

      ercvdsptab[procngbnum] = ercvidxnum;        /* Write back updated receive index       */
      break;                                      /* Exit loop after processing remote mate */
    }

#ifndef DGRAPHCOARSENEDGECOUNT                    /* If we do not only want to count */
#ifdef SCOTCH_DEBUG_DGRAPH2
    if (coaredgelocnum > (coargrafptr->edgelocsiz + coargrafptr->baseval)) { /* Number of local edges can be reached, not exceeded */
      errorPrint (STRINGIFY (DGRAPHCOARSENEDGENAME) ": internal error (3)");
      return (1);
    }
#endif /* SCOTCH_DEBUG_DGRAPH2 */
    coarveloloctax[coarvertlocnum] = coarvelolocval; /* Fill coarse vertex load array */
    coarvelolocsum += coarvelolocval;
    coaredgeloctmp  = coaredgelocnum - coaredgeloctmp; /* Compute degree of current vertex */
    if (coardegrlocmax < coaredgeloctmp)
      coardegrlocmax = coaredgeloctmp;
#if (defined SCOTCH_PTHREAD) && (! defined DGRAPHCOARSENNOTHREAD)
    if ((coarptr->flagval & DGRAPHCOARSENNOCOMPACT) != 0) /* Only for non-compact, multi-threaded graphs */
      coargrafptr->vendloctax[coarvertlocnum] = coaredgelocnum;
#endif /* (defined SCOTCH_PTHREAD) && (! defined DGRAPHCOARSENNOTHREAD) */
#endif /* DGRAPHCOARSENEDGECOUNT */
  }                                               /* End of (local) edge array not marked since will be done by calling routine */

  thrdptr->coaredgelocbas = coaredgelocnum;       /* Record end of edge sub-array or counted number of edges */
#ifndef DGRAPHCOARSENEDGECOUNT
  thrdptr->velolocsum = coarvelolocsum;
  thrdptr->degrlocmax = coardegrlocmax;
#endif /* DGRAPHCOARSENEDGECOUNT */

  return (0);
}
