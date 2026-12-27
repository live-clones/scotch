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
/**   NAME       : graph_connected.h                       **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : These lines are the data declarations   **/
/**                for the connected component             **/
/**                computation routine.                    **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 21 dec 2026     **/
/**                                                        **/
/**   NOTES      : # The union-find principle of this code **/
/**                  derives from a contribution by        **/
/**                  Clement Barthelemy.                   **/
/**                                                        **/
/************************************************************/

/*
**  The defines.
*/

#if (! defined SCOTCH_PTHREAD) && (! defined GRAPHCONNECTEDNOTHREAD)
#define GRAPHCONNECTEDNOTHREAD
#endif /* (! defined SCOTCH_PTHREAD) && (! defined GRAPHCONNECTEDNOTHREAD) */

/*
**  The type and structure definitions.
*/

#ifdef SCOTCH_GRAPH_CONNECTED

/*+ The thread-specific data block. +*/

typedef struct GraphConnectedThread_ {
  Gnum                      vertbas;              /*+ Start of local vertex range      +*/
  Gnum                      vertnnd;              /*+ End of local vertex range        +*/
  Gnum                      scantab[2];           /*+ Area for scan on number of roots +*/
} GraphConnectedThread;

/*+ The thread-independent data block. +*/

typedef struct GraphConnectedData_ {
  const Graph *             grafptr;              /*+ Graph to process                          +*/
  const Gnum *              parttax;              /*+ Part array, or NULL                       +*/
  Gnum *                    roottax;              /*+ Root array of union-find forest           +*/
  Gnum *                    comptax;              /*+ Component array to fill                   +*/
  Gnum                      compnbr;              /*+ Number of components, set by last thread  +*/
  GraphConnectedThread *    thrdtab;              /*+ Array of thread-specific data             +*/
} GraphConnectedData;

#endif /* SCOTCH_GRAPH_CONNECTED */

/*
**  The function prototypes.
*/

int                         graphConnected      (const Graph * restrict const, const Gnum * restrict const, Gnum * restrict const, Gnum * restrict const, Context * restrict const);
