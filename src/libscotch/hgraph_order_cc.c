/* Copyright 2018,2021,2023-2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : hgraph_order_cc.c                       **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module orders a subgraph by        **/
/**                ordering separately its connected       **/
/**                components.                             **/
/**                                                        **/
/**   DATES      : # Version 6.0  : from : 04 apr 2018     **/
/**                                 to   : 06 jun 2018     **/
/**                # Version 7.0  : from : 26 apr 2021     **/
/**                                 to   : 14 apr 2026     **/
/**                # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include "module.h"
#include "common.h"
#include "parser.h"
#include "graph.h"
#include "graph_connected.h"
#include "order.h"
#include "hgraph.h"
#include "hgraph_order_cc.h"
#include "hgraph_order_st.h"

/*****************************/
/*                           */
/* This is the main routine. */
/*                           */
/*****************************/

/* This routine performs the ordering.
** It returns:
** - 0   : if the ordering could be computed.
** - !0  : on error.
*/

int
hgraphOrderCc (
Hgraph * restrict const                   grafptr,
Order * restrict const                    ordeptr,
const Gnum                                ordenum, /*+ Zero-based ordering number +*/
OrderCblk * restrict const                cblkptr, /*+ Single column-block        +*/
const HgraphOrderCcParam * restrict const paraptr)
{
  Hgraph              indgrafdat;
  Graph               nhlgrafdat;                 /* Non-halo view of halo graph              */
  Gnum * restrict     comptax;                    /* Component array                          */
  Gnum * restrict     roottab;                    /* Array of root indices in queutab         */
  Gnum                rootnbr;                    /* Number of connected components           */
  Gnum                rootnum;
  Gnum * restrict     queutab;                    /* Sub-lists of vertices of every component */
  Gnum                vertnum;
  int                 o;

  if (memAllocGroup ((void **) (void *)
                     &queutab, (size_t) ( grafptr->vnohnbr      * sizeof (Gnum)),
                     &roottab, (size_t) ((grafptr->vnohnbr + 1) * sizeof (Gnum)), /* TRICK: +1 to store end index */
                     &comptax, (size_t) ( grafptr->vnohnbr      * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("hgraphOrderCc: out of memory");
    return (1);
  }
  comptax -= grafptr->s.baseval;

  nhlgrafdat = grafptr->s;                        /* TRICK: non-halo view of the halo graph, sharing its arrays */
  nhlgrafdat.vertnbr = grafptr->vnohnbr;          /* Halo vertices are not considered                           */
  nhlgrafdat.vertnnd = grafptr->vnohnnd;
  nhlgrafdat.vendtax = grafptr->vnhdtax;          /* Edges to halo vertices are not considered */
  if (graphConnected (&nhlgrafdat, NULL, &rootnbr, comptax, grafptr->contptr) != 0) {
    errorPrint ("hgraphOrderCc: cannot compute connected components");
    memFree    (queutab);                         /* Free group leader */
    return (1);
  }

  if (rootnbr == 1) {                             /* If only one connected component                                   */
    memFree (queutab);                            /* Free group leader                                                 */
    return  (hgraphOrderSt (grafptr, ordeptr, ordenum, cblkptr, paraptr->straptr)); /* Perform strategy on whole graph */
  }

  memSet (roottab, 0, (rootnbr + 1) * sizeof (Gnum)); /* Sort vertices by component, keeping them in ascending order */
  for (vertnum = grafptr->s.baseval; vertnum < grafptr->vnohnnd; vertnum ++)
    roottab[comptax[vertnum] + 1] ++;             /* Count vertices of every component */
  for (rootnum = 1; rootnum < rootnbr; rootnum ++)
    roottab[rootnum] += roottab[rootnum - 1];     /* Compute start indices of components */
  roottab[rootnbr] = grafptr->vnohnbr;            /* Record end index                    */
  for (vertnum = grafptr->s.baseval; vertnum < grafptr->vnohnnd; vertnum ++)
    queutab[roottab[comptax[vertnum]] ++] = vertnum; /* Start indices become those of next components */
  for (rootnum = rootnbr - 1; rootnum > 0; rootnum --)
    roottab[rootnum] = roottab[rootnum - 1];      /* Restore start indices */
  roottab[0] = 0;

  if ((cblkptr->cblktab = (OrderCblk *) memAlloc (rootnbr * sizeof (OrderCblk))) == NULL) {
    errorPrint ("hgraphOrderCc: out of memory");
    memFree    (queutab);
    return (1);
  }
#ifdef SCOTCH_PTHREAD
  pthread_mutex_lock (&ordeptr->mutedat);
#endif /* SCOTCH_PTHREAD */
  ordeptr->treenbr += rootnbr;                    /* These more number of tree nodes    */
  ordeptr->cblknbr += rootnbr - 1;                /* These more number of column blocks */
#ifdef SCOTCH_PTHREAD
  pthread_mutex_unlock (&ordeptr->mutedat);
#endif /* SCOTCH_PTHREAD */
  cblkptr->typeval = ORDERCBLKDICO;               /* Node becomes a set of disconnected components */
  cblkptr->cblknbr = rootnbr;

  o = 0;                                          /* Assume everything will be all right */

  for (rootnum = 0; rootnum < rootnbr; rootnum ++) { /* Initialize tree node array */
    Gnum                vnodnbr;

    vnodnbr = roottab[rootnum + 1] - roottab[rootnum];
    cblkptr->cblktab[rootnum].typeval = ORDERCBLKLEAF;
    cblkptr->cblktab[rootnum].vnodnbr = vnodnbr;
    cblkptr->cblktab[rootnum].cblknbr = 0;
    cblkptr->cblktab[rootnum].cblktab = NULL;

    if (hgraphInduceList (grafptr, vnodnbr, &queutab[roottab[rootnum]], grafptr->s.vertnbr - grafptr->vnohnbr, &indgrafdat) != 0) {
      errorPrint ("hgraphOrderCc: cannot create induced graph");
      memFree    (queutab);                       /* Free group leader */
      return (1);
    }

    o = hgraphOrderSt (&indgrafdat, ordeptr, ordenum + roottab[rootnum], /* Perform strategy on induced subgraph */
                       &cblkptr->cblktab[rootnum], paraptr->straptr);

    hgraphExit (&indgrafdat);

    if (o != 0) {
      errorPrint ("hgraphOrderCc: cannot compute ordering on induced graph");
      break;
    }
  }

  memFree (queutab);

  return (o);
}
