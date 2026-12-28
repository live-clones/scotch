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
/**   NAME       : dgraph_quotient.h                       **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This file contains the data declara -   **/
/**                tions for the distributed quotienting   **/
/**                routine.                                **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 feb 2025     **/
/**                                 to   : 30 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines.
*/

#if (! defined SCOTCH_PTHREAD) && (! defined DGRAPHQUOTIENTNOTHREAD)
#define DGRAPHQUOTIENTNOTHREAD
#endif /* (! defined SCOTCH_PTHREAD) && (! defined DGRAPHQUOTIENTNOTHREAD) */

/*+ Flags of the quotienting routine. +*/

#define DGRAPHQUOTIENTNONE          0x0000        /*+ No flags                                        +*/
#define DGRAPHQUOTIENTVELO          0x0001        /*+ Build coarse vertex loads                       +*/
#define DGRAPHQUOTIENTEDLO          0x0002        /*+ Build coarse edge loads                         +*/
#define DGRAPHQUOTIENTLOCL          0x0004        /*+ Coarse vertices held by owners of fine vertices +*/

/*+ Prime number for hashing vertex numbers. +*/

#define DGRAPHQUOTIENTHASHPRIME     17            /*+ Prime number +*/

/*
**  The type and structure definitions.
*/

#ifdef SCOTCH_DGRAPH_QUOTIENT

/*+ A table made of such elements is used
    to build the edge array of the quotient
    graph, by merging the edges of the fine
    vertices of every coarse vertex.         +*/

typedef struct DgraphQuotientHash_ {
  Gnum                      vertlocnum;           /*+ Origin vertex (i.e. pass) number +*/
  Gnum                      vertlocend;           /*+ Other end vertex number          +*/
  Gnum                      edgelocnum;           /*+ Number of corresponding edge     +*/
} DgraphQuotientHash;

/*+ The thread-specific data block. It holds
    the range of coarse vertices processed by
    the thread, the start index of its edge
    sub-array, and the values to be scanned
    and reduced across threads.               +*/

typedef struct DgraphQuotientThread_ {
  DgraphQuotientHash *      hashtab;              /*+ Local hash table                                       +*/
  Gnum                      vertlocbas;           /*+ Minimum local coarse vertex number                     +*/
  Gnum                      vertlocnnd;           /*+ After-last local coarse vertex number                  +*/
  Gnum                      edgelocbas;           /*+ Start index of edge sub-array, from upper bounds       +*/
  Gnum                      edgelocdst;           /*+ Start index of edge sub-array in compact edge array    +*/
  Gnum                      edgelocnbr;           /*+ Number of coarse edges created by the thread           +*/
  Gnum                      velolocsum;           /*+ Sum of vertex loads, for final reduce-sum operation    +*/
  Gnum                      degrlocmax;           /*+ Maximum degree, for final reduce-max operation         +*/
  Gnum                      scantab[2];           /*+ Area for scan-sum operation on numbers of coarse edges +*/
  int                       retuval;              /*+ Return value, for final reduce-or operation            +*/
} DgraphQuotientThread;

/*+ The type of the edge merging routines. +*/

struct DgraphQuotientData_;

typedef int (* DgraphQuotientEdgeFunc) (const struct DgraphQuotientData_ * restrict const, DgraphQuotientThread * restrict const);

/*+ This structure gathers all data necessary
    to the merging of the edges of the fine
    vertices of every coarse vertex. Fine
    vertices are given as fine vertex
    references: a non-negative reference is a
    local fine vertex, read from the fine graph
    arrays; a negative reference is the
    complement of the index of the degree slot
    of the record of a fine vertex received
    from another process.                       +*/

typedef struct DgraphQuotientData_ {
  const Dgraph *            finegrafptr;          /*+ Pointer to fine graph                              +*/
  Dgraph *                  coargrafptr;          /*+ Pointer to coarse graph which is built             +*/
  const Gnum *              coargsttax;           /*+ Fine-to-coarse vertex array, ghosts included       +*/
  const Gnum *              partgsttax;           /*+ Part array, ghosts included, or NULL               +*/
  const Gnum *              coarvrefloctax;       /*+ Start of fine vertex references of coarse vertices +*/
  const Gnum *              finevrefloctab;       /*+ Array of fine vertex references                    +*/
  const Gnum *              drcvdattab;           /*+ Array of received fine vertex records              +*/
  Gnum                      coarhashsiz;          /*+ Initial size of hash tables                        +*/
  DgraphQuotientThread *    thrdtab;              /*+ Array of thread data blocks                        +*/
  DgraphQuotientEdgeFunc    edgefuncptr;          /*+ Edge merging routine                               +*/
} DgraphQuotientData;

#endif /* SCOTCH_DGRAPH_QUOTIENT */

/*
**  The function prototypes.
*/

int                         dgraphQuotient      (Dgraph * restrict const, Dgraph * restrict const, const Gnum * restrict const, const Gnum, Context * restrict const);
int                         dgraphQuotient2     (Dgraph * restrict const, Dgraph * restrict const, const Gnum * restrict const, const Gnum, const Cnum * restrict const, const Gnum * restrict const, const int, Context * restrict const);
