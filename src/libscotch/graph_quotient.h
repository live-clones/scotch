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
/**   NAME       : graph_quotient.h                        **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : These lines are the data declarations   **/
/**                for the quotient graph manufacturing    **/
/**                functions.                              **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 24 jan 2025     **/
/**                                 to   : 24 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This code greatly derives from that   **/
/**                  in "graph_coarsen.h".                 **/
/**                                                        **/
/************************************************************/

/*
**  The defines.
*/

#if (! defined SCOTCH_PTHREAD) && (! defined GRAPHQUOTIENTNOTHREAD)
#define GRAPHQUOTIENTNOTHREAD
#endif /* (! defined SCOTCH_PTHREAD) && (! defined GRAPHQUOTIENTNOTHREAD) */

/*+ Graph option flags. Their values must be equal
    to those defined in library.h and library_f.h  +*/

#define GRAPHQUOTIENTNONE            0x0000        /*+ No options set             +*/

#define GRAPHQUOTIENTNOCOMPACT       0x1000        /*+ Create a non-compact graph +*/

/*+ Prime number for hashing vertex numbers. +*/

#define GRAPHQUOTIENTHASHPRIME       1049          /*+ Prime number +*/

/*+ Index of the error slot of a phase of the
    threaded algorithm, given the phase number
    (from 0 to 4, see graphQuotient3()): even
    phases use slot 0, and odd phases slot 1.
    Phases are separated by barriers, so that
    threads are at most one phase apart: a
    thread which tests the slot of the phase
    it has just completed cannot see an error
    raised in the next phase by a faster
    thread. Slots are only set to a non-zero
    value, on error.                           +*/

#define GRAPHQUOTIENTERRORSLOT(p)   ((p) & 1)

/*
**  The type and structure definitions.
*/

#ifdef SCOTCH_GRAPH_QUOTIENT

/*+ A table made of such elements is used during
    coarsening to build the edge array of the new
    graph, after the labeling of the vertices.    +*/

typedef struct GraphQuotientHash_ {
  Gnum                      coarvertnum;          /*+ Origin vertex (i.e. pass) number +*/
  Gnum                      coarvertend;          /*+ Other end vertex number          +*/
  Gnum                      coaredgenum;          /*+ Number of corresponding edge     +*/
} GraphQuotientHash;

/*+ The thread-specific data block. +*/

typedef struct GraphQuotientThread_ {
  GraphQuotientHash *       coarhashtab;          /*+ End vertex of the local hash table +*/
  Gnum                      coarhashsiz;          /*+ Local hash table size              +*/
  Gnum                      coarhashmax;          /*+ Local hash table maximum capacity  +*/
  Gnum                      coarvertnnd;          /*+ After-last coarse vertex number    +*/
  Gnum                      coarvertbas;          /*+ Minimum coarse vertex number       +*/
  Gnum                      coarvertnbr;          /*+ Number of coarse vertices to date  +*/
  Gnum                      coaredgebas;          /*+ Minimum coarse edge number         +*/
  Gnum                      coaredloadj;          /*+ Local coarse edge load sum adjust  +*/
  Gnum                      coardegrmax;          /*+ Local maximum degree               +*/
  Gnum                      finevertbas;          /*+ Start of fine vertex range         +*/
  Gnum                      finevertnnd;          /*+ End of fine vertex range           +*/
  Gnum                      coarvertfil;          /*+ Coarse vertices reached first      +*/
  Gnum                      scantab[2];           /*+ Array for the scan operator        +*/
} GraphQuotientThread;

/*+ The coarsening routine parameter
    structure. It contains the
    thread-independent data.         +*/

typedef struct GraphQuotientData_ {
  int                       flagval;              /*+ Flags for controlling coarsening                    +*/
  const Graph *             finegrafptr;          /*+ Fine graph to perform coarsening on                 +*/
  const Gnum *              finecoartax;          /*+ Fine-to-coarse array                                +*/
  Graph *                   coargrafptr;          /*+ Coarse graph to build                               +*/
  Gnum                      coarvertnbr;          /*+ Global number of coarse vertices                    +*/
  Gnum                      coarhashsiz;          /*+ Initial size for local hash tables                  +*/
  Gnum *                    frsttax;              /*+ First fine vertex to coarse per coarvertnum         +*/
  Gnum *                    nexttax;              /*+ Next fine vertices list to coarse per coarsevertnum +*/
  GraphQuotientThread *     thrdtab;              /*+ Array of thread-specific data                       +*/
  volatile int              retutab[2];           /*+ Error slots of even and odd phases                  +*/
  Context *                 contptr;              /*+ Execution context                                   +*/
} GraphQuotientData;

/*+ The sort structure, used to sort the
    graph edge array and edge load array
    when a deterministic output graph is
    expected.                            +*/

typedef struct {
  Gnum                      vertend;              /*+ End vertex number: FIRST +*/
  Gnum                      edgenum;              /*+ Edge number              +*/
} GraphQuotientEdgeSort;

#endif /* SCOTCH_GRAPH_QUOTIENT */

/*
**  The function prototypes.
*/

#ifdef SCOTCH_GRAPH_QUOTIENT
#ifndef GRAPHQUOTIENTNOTHREAD
static int                  graphQuotientEdgeCt (const GraphQuotientData * restrict const, GraphQuotientThread * restrict const);
#endif /* GRAPHQUOTIENTNOTHREAD */
static int                  graphQuotientEdgeLl (const GraphQuotientData * restrict const, GraphQuotientThread * restrict const);
static int                  graphQuotientEdgeLu (const GraphQuotientData * restrict const, GraphQuotientThread * restrict const);
#endif /* SCOTCH_GRAPH_QUOTIENT */

int                         graphQuotient       (const Graph * restrict const, Graph * restrict const, const Gnum * restrict const, const Gnum, Context * restrict const);
