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
/**   NAME       : kgraph_map_cn.c                         **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module reconnects the parts of a   **/
/**                k-way mapping which are made of         **/
/**                several connected components, by        **/
/**                moving their smaller components to      **/
/**                neighbor parts. Load balance is not     **/
/**                enforced.                               **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 28 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#define SCOTCH_KGRAPH_MAP_CN

#include "module.h"
#include "common.h"
#include "graph.h"
#include "graph_connected.h"
#include "graph_quotient_edge.h"
#include "graph_quotient.h"
#include "arch.h"
#include "mapping.h"
#include "kgraph.h"
#include "kgraph_map_cn.h"

/******************************/
/*                            */
/* These are the subroutines. */
/*                            */
/******************************/

/* This routine computes, for every part index,
** the smallest part index which has the same
** domain. This canonical index is called the
** "color" of the part. Two part indices may
** share the same domain, for instance when
** fixed vertices are placed in specific parts.
** It returns:
** - void  : in all cases.
*/

static
void
kgraphMapCnColor (
const Kgraph * restrict const     grafptr,
KgraphMapCnSort * restrict const  sorttab,        /*+ Work array [domnnbr] +*/
Gnum * restrict const             colrtab)        /*+ Color array to fill  +*/
{
  Anum                sortnum;
  Anum                sortbas;

  const Arch * restrict const     archptr = grafptr->m.archptr;
  const ArchDom * restrict const  domntab = grafptr->m.domntab;
  const Anum                      domnnbr = grafptr->m.domnnbr;

  for (sortnum = 0; sortnum < domnnbr; sortnum ++) {
    sorttab[sortnum].domnnum = (Gnum) archDomNum  (archptr, &domntab[sortnum]);
    sorttab[sortnum].domnsiz = (Gnum) archDomSize (archptr, &domntab[sortnum]);
    sorttab[sortnum].partnum = (Gnum) sortnum;
  }
  intSort3asc2 (sorttab, domnnbr);                /* Sort by domain number and size, then by part index */

  for (sortbas = 0; sortbas < domnnbr; ) {        /* For all runs of identical keys */
    Anum                sortnnd;

    for (sortnnd = sortbas + 1;
         (sortnnd < domnnbr) &&
         (sorttab[sortnnd].domnnum == sorttab[sortbas].domnnum) &&
         (sorttab[sortnnd].domnsiz == sorttab[sortbas].domnsiz); sortnnd ++) ;

    for (sortnum = sortbas; sortnum < sortnnd; sortnum ++) /* Mark all parts of run as not colored */
      colrtab[sorttab[sortnum].partnum] = -1;

    for (sortnum = sortbas; sortnum < sortnnd; sortnum ++) { /* Parts of the run are in ascending index order */
      Gnum                partnum;
      Anum                sorttmp;

      partnum = sorttab[sortnum].partnum;
      if (colrtab[partnum] >= 0)                  /* If part already colored */
        continue;

      colrtab[partnum] = partnum;                 /* Part is the canonical one for its domain                 */
      for (sorttmp = sortnum + 1; sorttmp < sortnnd; sorttmp ++) { /* Same number and size: equal if included */
        Gnum                parttmp;

        parttmp = sorttab[sorttmp].partnum;
        if ((colrtab[parttmp] < 0) &&
            (archDomIncl (archptr, &domntab[partnum], &domntab[parttmp]) != 0))
          colrtab[parttmp] = partnum;
      }
    }

    sortbas = sortnnd;
  }
}

/* This routine computes the new colors of the
** vertices of the quotient graph, the vertices of
** which are the connected components of the parts.
** Within every set of same-colored connected
** quotient vertices, that is, every connected
** component of a color, the heaviest set of every
** color, as well as any set comprising fixed
** vertices, is kept. All other sets are "small":
** their quotient vertices are given the colors of
** their neighbors, by breadth-first traversal of
** the quotient graph from the kept sets, layer
** after layer, every vertex taking the color of
** its least loaded (relatively to its target
** average load) already colored neighbor.
** Since this routine only depends on the given
** quotient graph and color data, it is also used
** by kdgraphMapCn(), on the centralized quotient
** graph of a distributed mapping.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
kgraphMapCnMerge (
const Graph * restrict const      qgrfptr,        /*+ Quotient graph of the connected components of parts     +*/
const Gnum * restrict const       qvcotax,        /*+ Color of quotient vertices                              +*/
const Gnum * restrict const       qfixtax,        /*+ Flag set if quotient vertex has fixed vertices, or NULL +*/
Gnum * restrict const             qnewtax,        /*+ New color of quotient vertices, -1 if unchanged         +*/
Gnum * restrict const             colotab,        /*+ Work array of size colrnbr                              +*/
const Gnum * restrict const       cploavg,        /*+ Target average load of every color                      +*/
const Anum                        colrnbr,        /*+ Number of colors                                        +*/
Context * restrict const          contptr)        /*+ Execution context                                       +*/
{
  Gnum * restrict     grpttax;                    /* Color component of quotient vertices    */
  Gnum * restrict     grlotab;                    /* Load of every color component           */
  Gnum * restrict     grfltab;                    /* Flag set if color component is kept     */
  Gnum * restrict     queutab;                    /* Queue of layers of quotient vertices    */
  Gnum *              cbsttab;                    /* Heaviest color component of every color */
  Gnum                grplnbr;
  Gnum                grplnum;
  Gnum                qvernum;
  Gnum                qvernnd;
  Gnum                queuhead;                   /* Start of current layer                  */
  Gnum                queutail;                   /* End of current layer                    */
  Anum                colrnum;

  const Gnum                  baseval = qgrfptr->baseval;
  const Gnum                  qvernbr = qgrfptr->vertnbr;
  const Gnum * restrict const qvertax = qgrfptr->verttax;
  const Gnum * restrict const qvndtax = qgrfptr->vendtax;
  const Gnum * restrict const qvlotax = qgrfptr->velotax; /* Quotient graphs always have vertex loads */
  const Gnum * restrict const qedgtax = qgrfptr->edgetax;

  if (memAllocGroup ((void **) (void *)
                     &grpttax, (size_t) (qvernbr * sizeof (Gnum)),
                     &grlotab, (size_t) (qvernbr * sizeof (Gnum)),
                     &grfltab, (size_t) (qvernbr * sizeof (Gnum)),
                     &queutab, (size_t) (qvernbr * sizeof (Gnum)),
                     &cbsttab, (size_t) (colrnbr  * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("kgraphMapCnMerge: out of memory");
    return (1);
  }
  grpttax -= baseval;

  if (graphConnected (qgrfptr, qvcotax, &grplnbr, grpttax, contptr) != 0) { /* Color components */
    errorPrint ("kgraphMapCnMerge: cannot compute color components");
    memFree    (grpttax + baseval);               /* Free group leader */
    return (1);
  }

  memSet (grlotab, 0, grplnbr * sizeof (Gnum));
  memSet (grfltab, 0, grplnbr * sizeof (Gnum));
  for (qvernum = baseval, qvernnd = qvernbr + baseval; qvernum < qvernnd; qvernum ++) {
    grplnum = grpttax[qvernum];
    grlotab[grplnum] += qvlotax[qvernum];
    if (qfixtax != NULL)                          /* Color components with fixed vertices are kept */
      grfltab[grplnum] |= qfixtax[qvernum];
  }

  for (colrnum = 0; colrnum < colrnbr; colrnum ++)
    cbsttab[colrnum] = -1;
  for (qvernum = baseval; qvernum < qvernnd; qvernum ++) { /* Find heaviest color component of every color */
    Gnum                colrval;
    Gnum                grplbst;

    colrval = qvcotax[qvernum];
    grplnum = grpttax[qvernum];
    grplbst = cbsttab[colrval];
    if ((grplbst < 0) ||                          /* Ties are broken in favor of the first component */
        (grlotab[grplnum] > grlotab[grplbst]))
      cbsttab[colrval] = grplnum;
  }
  for (qvernum = baseval; qvernum < qvernnd; qvernum ++) { /* Flag kept color components */
    grplnum = grpttax[qvernum];
    if (cbsttab[qvcotax[qvernum]] == grplnum)
      grfltab[grplnum] = 1;
  }

  memSet (colotab, 0, colrnbr * sizeof (Gnum));
  for (qvernum = baseval, queutail = 0; qvernum < qvernnd; qvernum ++) { /* Build first layer from kept vertices */
    if (grfltab[grpttax[qvernum]] != 0) {
      qnewtax[qvernum] = qvcotax[qvernum];        /* Kept vertex keeps its color */
      colotab[qvcotax[qvernum]] += qvlotax[qvernum];
      queutab[queutail ++] = qvernum;
    }
    else
      qnewtax[qvernum] = -1;                      /* Vertex not colored yet */
  }

  for (queuhead = 0; queuhead < queutail; ) {     /* For all layers */
    Gnum                queunum;
    Gnum                queunnd;

    for (queunum = queuhead, queunnd = queutail; queunum < queunnd; queunum ++) { /* Find vertices of next layer */
      Gnum                qedgenum;

      qvernum = queutab[queunum];
      for (qedgenum = qvertax[qvernum]; qedgenum < qvndtax[qvernum]; qedgenum ++) {
        Gnum                qvertend;

        qvertend = qedgtax[qedgenum];
        if (qnewtax[qvertend] == -1) {            /* If vertex neither colored nor in next layer */
          qnewtax[qvertend] = -2;                 /* Mark it as in next layer                    */
          queutab[queutail ++] = qvertend;
        }
      }
    }
    queuhead = queunnd;
    intSort1asc1 (queutab + queuhead, queutail - queuhead); /* Process layer in ascending order, so that result is deterministic */

    for (queunum = queuhead; queunum < queutail; queunum ++) { /* Color vertices of next layer */
      Gnum                qedgenum;
      Gnum                colrbst;

      qvernum = queutab[queunum];
      for (qedgenum = qvertax[qvernum], colrbst = -1; qedgenum < qvndtax[qvernum]; qedgenum ++) {
        Gnum                colrval;

        colrval = qnewtax[qedgtax[qedgenum]];
        if ((colrval < 0) || (colrval == colrbst)) /* If neighbor not colored, or color already considered */
          continue;
        if ((colrbst < 0) ||                      /* Compare load ratios: colotab[c] / cploavg[c] */
            (((double) colotab[colrval] * (double) cploavg[colrbst]) <
             ((double) colotab[colrbst] * (double) cploavg[colrval])) ||
            ((((double) colotab[colrval] * (double) cploavg[colrbst]) ==
              ((double) colotab[colrbst] * (double) cploavg[colrval])) &&
             (colrval < colrbst)))                /* Ties are broken in favor of smallest color */
          colrbst = colrval;
      }
#ifdef SCOTCH_DEBUG_KGRAPH2
      if (colrbst < 0) {                          /* Every vertex of a layer has a colored neighbor */
        errorPrint ("kgraphMapCnMerge: internal error");
        memFree    (grpttax + baseval);
        return (1);
      }
#endif /* SCOTCH_DEBUG_KGRAPH2 */
      qnewtax[qvernum]  = colrbst;
      colotab[colrbst] += qvlotax[qvernum];       /* Update load of color after merge */
    }
  }

  memFree (grpttax + baseval);                    /* Free group leader */

  return (0);
}

/*****************************/
/*                           */
/* This is the main routine. */
/*                           */
/*****************************/

/* This routine reconnects the parts of the given
** mapping. If every color, that is, every domain,
** is connected, the mapping is left unchanged. Else,
** the quotient graph of the connected components
** of the parts is built, in which the small
** components of every color are merged with their
** least loaded neighbor parts. Moved vertices
** are placed in the smallest part index of their
** new color which holds non-fixed vertices.
** It returns:
** - 0   : if the mapping could be computed.
** - !0  : on error.
*/

int
kgraphMapCn (
Kgraph * restrict const     grafptr)              /*+ Graph +*/
{
  Graph               qgrfdat;                    /* Quotient graph of connected components of parts */
  KgraphMapCnSort *   sorttab;
  Gnum * restrict     colrtab;                    /* Color of every part index                       */
  Gnum * restrict     colotab;                    /* Load of every color                             */
  Gnum * restrict     codetab;                    /* Destination part index of every color           */
  Gnum * restrict     colrtax;                    /* Vertex color array, then part array             */
  Gnum * restrict     comptax;                    /* Vertex component array                          */
  Gnum * restrict     qvcotax;                    /* Quotient vertex color array                     */
  Gnum * restrict     qfixtax;                    /* Quotient vertex fixed flag array                */
  Gnum * restrict     qnewtax;                    /* Quotient vertex new color array                 */
  Gnum                compnbr;
  Gnum                colrnbr;                    /* Number of colors in use                         */
  Gnum                qvernbr;
  Gnum                vertnum;
  Gnum                vertnnd;
  Gnum                movenbr;                    /* Number of vertices which changed parts          */
  int                 o;

  const Gnum                  baseval = grafptr->s.baseval;
  const Anum                  domnnbr = grafptr->m.domnnbr;
  Anum * restrict const       parttax = grafptr->m.parttax;
  const Anum * restrict const pfixtax = grafptr->pfixtax;

  if (domnnbr <= 1)                               /* Nothing to reconnect with a single part */
    return (0);

  if (memAllocGroup ((void **) (void *)
                     &sorttab, (size_t) (domnnbr * sizeof (KgraphMapCnSort)),
                     &colrtab, (size_t) (domnnbr * sizeof (Gnum)),
                     &colotab, (size_t) (domnnbr * sizeof (Gnum)),
                     &codetab, (size_t) (domnnbr * sizeof (Gnum)),
                     &colrtax, (size_t) (grafptr->s.vertnbr * sizeof (Gnum)),
                     &comptax, (size_t) (grafptr->s.vertnbr * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("kgraphMapCn: out of memory (1)");
    return (1);
  }
  colrtax -= baseval;
  comptax -= baseval;

  kgraphMapCnColor (grafptr, sorttab, colrtab);   /* Compute colors of part indices */

  memSet (colotab, 0, domnnbr * sizeof (Gnum));   /* Use colotab to flag colors in use */
  for (vertnum = baseval, vertnnd = grafptr->s.vertnnd, colrnbr = 0; vertnum < vertnnd; vertnum ++) {
    Gnum                colrval;

    colrval = colrtab[parttax[vertnum]];
    colrtax[vertnum] = colrval;
    if (colotab[colrval] == 0) {
      colotab[colrval] = 1;
      colrnbr ++;
    }
  }

  if (graphConnected (&grafptr->s, colrtax, &compnbr, comptax, grafptr->contptr) != 0) { /* Components of colors */
    errorPrint ("kgraphMapCn: cannot compute color components");
    memFree    (sorttab);                         /* Free group leader */
    return (1);
  }
  if (compnbr == colrnbr) {                       /* If every color is connected, nothing to do */
    memFree (sorttab);
    return  (0);
  }

  for (vertnum = baseval; vertnum < vertnnd; vertnum ++) /* Components of parts are computed on part indices only */
    colrtax[vertnum] = (Gnum) parttax[vertnum];
  if (graphConnected (&grafptr->s, colrtax, &qvernbr, comptax, grafptr->contptr) != 0) {
    errorPrint ("kgraphMapCn: cannot compute part components");
    memFree    (sorttab);
    return (1);
  }
  for (vertnum = baseval; vertnum < vertnnd; vertnum ++) /* Build based fine-to-coarse array for quotient graph */
    colrtax[vertnum] = comptax[vertnum] + baseval;

  if (graphQuotient (&grafptr->s, &qgrfdat, colrtax + baseval, qvernbr, grafptr->contptr) != 0) {
    errorPrint ("kgraphMapCn: cannot build quotient graph");
    memFree    (sorttab);
    return (1);
  }

  if (memAllocGroup ((void **) (void *)
                     &qvcotax, (size_t) (qvernbr * sizeof (Gnum)),
                     &qfixtax, (size_t) (qvernbr * sizeof (Gnum)),
                     &qnewtax, (size_t) (qvernbr * sizeof (Gnum)), NULL) == NULL) {
    errorPrint ("kgraphMapCn: out of memory (2)");
    graphExit  (&qgrfdat);
    memFree    (sorttab);
    return (1);
  }
  qvcotax -= baseval;
  qfixtax -= baseval;
  qnewtax -= baseval;

  memSet (qfixtax + baseval, 0, qvernbr * sizeof (Gnum));
  for (vertnum = baseval; vertnum < vertnnd; vertnum ++) { /* Compute colors and fixed flags of quotient vertices */
    Gnum                qvernum;

    qvernum = colrtax[vertnum];
    qvcotax[qvernum] = colrtab[parttax[vertnum]];
    if ((pfixtax != NULL) && (pfixtax[vertnum] >= 0))
      qfixtax[qvernum] = 1;
  }

  o = kgraphMapCnMerge (&qgrfdat, qvcotax, qfixtax, qnewtax, colotab, grafptr->comploadavg, domnnbr, grafptr->contptr);

  if (o == 0) {
    Anum                partnum;

    memSet (colotab, 0, domnnbr * sizeof (Gnum)); /* Re-use colotab to flag parts holding non-fixed vertices */
    for (vertnum = baseval; vertnum < vertnnd; vertnum ++) {
      if ((pfixtax == NULL) || (pfixtax[vertnum] < 0))
        colotab[parttax[vertnum]] = 1;
    }
    memSet (codetab, ~0, domnnbr * sizeof (Gnum));
    for (partnum = 0; partnum < domnnbr; partnum ++) { /* Destination of color is its smallest part index which holds non-fixed vertices */
      Gnum                colrval;

      colrval = colrtab[partnum];
      if ((codetab[colrval] < 0) && (colotab[partnum] != 0))
        codetab[colrval] = partnum;
    }
    for (partnum = 0; partnum < domnnbr; partnum ++) { /* If color only holds fixed vertices, use its canonical part index */
      if ((colrtab[partnum] == partnum) && (codetab[partnum] < 0))
        codetab[partnum] = partnum;
    }

    for (vertnum = baseval, movenbr = 0; vertnum < vertnnd; vertnum ++) { /* Apply new colors to fine vertices */
      Gnum                qvernum;
      Gnum                colrval;

      qvernum = colrtax[vertnum];
      colrval  = qnewtax[qvernum];
      if ((colrval >= 0) && (colrval != qvcotax[qvernum])) { /* If quotient vertex changed color    */
        parttax[vertnum] = (Anum) codetab[colrval]; /* Move vertex to destination part of new color */
        movenbr ++;
      }
    }

    if (movenbr > 0) {                            /* If mapping changed */
      kgraphFron (grafptr);
      kgraphCost (grafptr);
    }
  }

  memFree   (qvcotax + baseval);                  /* Free group leader */
  graphExit (&qgrfdat);
  memFree   (sorttab);

#ifdef SCOTCH_DEBUG_KGRAPH2
  if ((o == 0) && (kgraphCheck (grafptr) != 0)) {
    errorPrint ("kgraphMapCn: inconsistent graph data");
    return (1);
  }
#endif /* SCOTCH_DEBUG_KGRAPH2 */

  return (o);
}
