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
/**   NAME       : graph_connected.c                       **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                Clement BARTHELEMY                      **/
/**                                                        **/
/**   FUNCTION   : This module computes the connected      **/
/**                components of a graph, possibly         **/
/**                restricted to the vertices of the       **/
/**                same part.                              **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This algorithm comes from:            **/
/**                  "Worst-case analysis of set union     **/
/**                  algorithms", R. E. Tarjan and J.      **/
/**                  van Leeuwen, J. of the ACM, 31 (2),   **/
/**                  pp. 245-281, 1984.                    **/
/**                  and, for its multi-threaded version,  **/
/**                  from:                                 **/
/**                  "Wait-free parallel algorithms for    **/
/**                  the union-find problem", R. J.        **/
/**                  Anderson and H. Woll, Proc. 23rd      **/
/**                  ACM STOC, pp. 370-380, 1991.          **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#define SCOTCH_GRAPH_CONNECTED

#include "module.h"
#include "common.h"
#include "graph.h"
#include "graph_connected.h"

/*************************************/
/*                                   */
/* The union-find handling routines. */
/*                                   */
/*************************************/

/* This routine returns the root of the
** tree containing the given vertex, and
** halves the path from the vertex to the
** root on the fly.
** It returns:
** - root  : in all cases.
*/

static
Gnum
graphConnectedFind (
Gnum * restrict const       roottax,
Gnum                        vertnum)
{
  Gnum                rootnum;

  while ((rootnum = roottax[vertnum]) != vertnum) { /* While root not reached */
    Gnum                rootnxt;

    rootnxt = roottax[rootnum];
    roottax[vertnum] = rootnxt;                   /* Path halving: link vertex to its grandparent */
    vertnum = rootnxt;
  }

  return (vertnum);
}

#ifndef GRAPHCONNECTEDNOTHREAD

/* This routine is the multi-threaded version
** of graphConnectedFind(). Path halving writes
** are benign races, since a vertex can only be
** linked to one of its ancestors, and roots
** are only modified by atomic operations.
** It returns:
** - root  : in all cases.
*/

static
Gnum
graphConnectedFindAtom (
volatile Gnum * const       roottax,
Gnum                        vertnum)
{
  Gnum                rootnum;

  while ((rootnum = roottax[vertnum]) != vertnum) { /* While root not reached */
    Gnum                rootnxt;

    rootnxt = roottax[rootnum];
    if (rootnxt != rootnum)                       /* If parent is not a root (any longer)         */
      roottax[vertnum] = rootnxt;                 /* Path halving: link vertex to its grandparent */
    vertnum = rootnxt;
  }

  return (vertnum);
}

/* This routine performs a prefix scan
** sum operation on a single Gnum value,
** backed by a temporary area.
*/

static
void
graphConnectedScan (
Gnum * restrict const       tlocptr,              /* Pointer to local area   */
Gnum * restrict const       tremptr,              /* Pointer to remote area  */
const int                   srcpval,              /* Source phase value      */
const int                   dstpval,              /* Destination phase value */
const void * const          globptr)              /* Unused                  */
{
  (void) globptr;                                 /* No global data needed */

  tlocptr[dstpval] = tlocptr[srcpval] + ((tremptr == NULL) ? 0 : tremptr[srcpval]);
}

/* This routine is the threaded core of the
** connected component computation. Each thread
** processes a slice of the vertex array. Trees
** are always linked by setting the root of
** greater index as a child of the root of
** smaller index, using an atomic compare-and-
** swap operation, so that the root of every
** tree is the vertex of smallest index of its
** component, whatever the thread scheduling.
** Consequently, the result is identical to that
** of the sequential version.
** It returns:
** - void  : in all cases.
*/

static
void
graphConnected2 (
ThreadDescriptor * restrict const   descptr,
GraphConnectedData * restrict const dataptr)
{
  Gnum                vertnum;
  Gnum                vertnnd;
  Gnum                rootnbr;
  Gnum                compnum;

  const int                         thrdnbr = threadNbr (descptr);
  const int                         thrdnum = threadNum (descptr);
  GraphConnectedThread * const      thrdptr = &dataptr->thrdtab[thrdnum];
  const Graph * restrict const      grafptr = dataptr->grafptr;
  const Gnum * restrict const       verttax = grafptr->verttax;
  const Gnum * restrict const       vendtax = grafptr->vendtax;
  const Gnum * restrict const       edgetax = grafptr->edgetax;
  const Gnum * restrict const       parttax = dataptr->parttax;
  volatile Gnum * const             roottax = dataptr->roottax;
  Gnum * restrict const             comptax = dataptr->comptax;

  thrdptr->vertbas = grafptr->baseval + DATASCAN (grafptr->vertnbr, thrdnbr, thrdnum);
  thrdptr->vertnnd = grafptr->baseval + DATASCAN (grafptr->vertnbr, thrdnbr, thrdnum + 1);

  for (vertnum = thrdptr->vertbas, vertnnd = thrdptr->vertnnd; vertnum < vertnnd; vertnum ++)
    roottax[vertnum] = vertnum;                   /* Every vertex is its own root */

  threadBarrier (descptr);                        /* Ensure all of roottax is initialized */

  for (vertnum = thrdptr->vertbas; vertnum < vertnnd; vertnum ++) {
    Gnum                edgenum;
    Gnum                edgennd;

    for (edgenum = verttax[vertnum], edgennd = vendtax[vertnum]; edgenum < edgennd; edgenum ++) {
      Gnum                vertend;

      vertend = edgetax[edgenum];
      if ((vertend >= vertnum) ||                 /* Process each edge only once, from its end of greater index */
          ((parttax != NULL) && (parttax[vertend] != parttax[vertnum]))) /* And only within parts               */
        continue;

      while (1) {                                 /* Until both trees are merged */
        Gnum                rootnum;
        Gnum                rootend;

        rootnum = graphConnectedFindAtom (roottax, vertnum);
        rootend = graphConnectedFindAtom (roottax, vertend);
        if (rootnum == rootend)                   /* If vertices already in the same tree */
          break;
        if (rootnum < rootend) {                  /* Root of greater index will become a child */
          Gnum                roottmp;

          roottmp = rootnum;
          rootnum = rootend;
          rootend = roottmp;
        }
        if (__sync_bool_compare_and_swap (&roottax[rootnum], rootnum, rootend)) /* If root not modified concurrently */
          break;
      }
    }
  }

  threadBarrier (descptr);                        /* Ensure all trees are complete */

  for (vertnum = thrdptr->vertbas, rootnbr = 0; vertnum < vertnnd; vertnum ++) { /* Flatten trees and count local roots */
    Gnum                rootnum;

    rootnum = graphConnectedFindAtom (roottax, vertnum);
    roottax[vertnum] = rootnum;
    if (rootnum == vertnum)
      rootnbr ++;
  }

  thrdptr->scantab[0] = rootnbr;
  threadScan (descptr, &thrdptr->scantab[0], sizeof (GraphConnectedThread), (ThreadScanFunc) graphConnectedScan, NULL); /* Barrier for flattened roottax */

  for (vertnum = thrdptr->vertbas, compnum = thrdptr->scantab[0] - rootnbr; /* Number local roots */
       vertnum < vertnnd; vertnum ++) {
    if (roottax[vertnum] == vertnum)
      comptax[vertnum] = compnum ++;
  }
  if (thrdnum == (thrdnbr - 1))                   /* Last thread knows the number of components */
    dataptr->compnbr = thrdptr->scantab[0];

  threadBarrier (descptr);                        /* Ensure all roots are numbered */

  for (vertnum = thrdptr->vertbas; vertnum < vertnnd; vertnum ++) { /* Number non-root vertices */
    Gnum                rootnum;

    rootnum = roottax[vertnum];
    if (rootnum != vertnum)
      comptax[vertnum] = comptax[rootnum];
  }
}

#endif /* GRAPHCONNECTEDNOTHREAD */

/************************************/
/*                                  */
/* The connected component routine. */
/*                                  */
/************************************/

/* This routine computes the connected
** components of the given graph. Two
** neighbor vertices belong to the same
** component if the given part array
** is NULL, or if they have the same
** part value. Components are numbered
** from 0, in ascending order of the
** smallest index of their vertices,
** so that the result is deterministic
** and does not depend on the number
** of threads.
** Since every edge is only processed
** from its end of greater index, edge
** ends not smaller than vertnnd, such
** as the ghost vertices of a distributed
** graph, are never accessed.
** The distributed routine
** dgraphConnected() relies on this
** property.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
graphConnected (
const Graph * restrict const  grafptr,            /*+ Graph to process                                 +*/
const Gnum * restrict const   parttax,            /*+ Based part array, or NULL for plain connectivity +*/
Gnum * restrict const         compptr,            /*+ Pointer to number of components                  +*/
Gnum * restrict const         comptax,            /*+ Based component array to fill                    +*/
Context * restrict const      contptr)            /*+ Execution context                                +*/
{
  Gnum * restrict     roottax;                    /* Root array of union-find forest */
  Gnum                vertnum;
  Gnum                vertnnd;
  Gnum                compnbr;
#ifndef GRAPHCONNECTEDNOTHREAD
  int                 thrdnbr;
#endif /* GRAPHCONNECTEDNOTHREAD */

  const Gnum                  baseval = grafptr->baseval;
  const Gnum * restrict const verttax = grafptr->verttax;
  const Gnum * restrict const vendtax = grafptr->vendtax;
  const Gnum * restrict const edgetax = grafptr->edgetax;

  if ((roottax = memAlloc (grafptr->vertnbr * sizeof (Gnum))) == NULL) {
    errorPrint ("graphConnected: out of memory (1)");
    return (1);
  }
  roottax -= baseval;

#ifndef GRAPHCONNECTEDNOTHREAD
  thrdnbr = contextThreadNbr (contptr);
  if (thrdnbr > 1) {                              /* If multi-threaded version wanted */
    GraphConnectedData  datadat;

    if ((datadat.thrdtab = memAlloc (thrdnbr * sizeof (GraphConnectedThread))) == NULL) {
      errorPrint ("graphConnected: out of memory (2)");
      memFree    (roottax + baseval);
      return (1);
    }
    datadat.grafptr = grafptr;
    datadat.parttax = parttax;
    datadat.roottax = roottax;
    datadat.comptax = comptax;
    datadat.compnbr = 0;

    contextThreadLaunch (contptr, (ThreadFunc) graphConnected2, (void *) &datadat);

    memFree (datadat.thrdtab);
    memFree (roottax + baseval);
    *compptr = datadat.compnbr;

    return (0);
  }
#endif /* GRAPHCONNECTEDNOTHREAD */

  for (vertnum = baseval, vertnnd = grafptr->vertnnd; vertnum < vertnnd; vertnum ++)
    roottax[vertnum] = vertnum;                   /* Every vertex is its own root */

  for (vertnum = baseval; vertnum < vertnnd; vertnum ++) {
    Gnum                edgenum;
    Gnum                edgennd;

    for (edgenum = verttax[vertnum], edgennd = vendtax[vertnum]; edgenum < edgennd; edgenum ++) {
      Gnum                vertend;
      Gnum                rootnum;
      Gnum                rootend;

      vertend = edgetax[edgenum];
      if ((vertend >= vertnum) ||                 /* Process each edge only once, from its end of greater index */
          ((parttax != NULL) && (parttax[vertend] != parttax[vertnum]))) /* And only within parts               */
        continue;

      rootnum = graphConnectedFind (roottax, vertnum);
      rootend = graphConnectedFind (roottax, vertend);
      if (rootnum < rootend)                      /* Root of greater index becomes a child */
        roottax[rootend] = rootnum;
      else if (rootnum > rootend)
        roottax[rootnum] = rootend;
    }
  }

  for (vertnum = baseval, compnbr = 0; vertnum < vertnnd; vertnum ++) { /* Roots have the smallest indices of their trees */
    Gnum                rootnum;

    rootnum = graphConnectedFind (roottax, vertnum);
    comptax[vertnum] = (rootnum == vertnum) ? compnbr ++ : comptax[rootnum]; /* Root already numbered if not current vertex */
  }

  memFree (roottax + baseval);
  *compptr = compnbr;

  return (0);
}
