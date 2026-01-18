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
/**   NAME       : graph_quotient_edge.h                   **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : These lines are the data declarations   **/
/**                for the quotient graph edge array       **/
/**                building functions.                     **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 18 jan 2026     **/
/**                                 to   : 18 jan 2026     **/
/**                                                        **/
/**   NOTES      : # This code greatly derives from that   **/
/**                  formerly in "graph_coarsen.h".        **/
/**                                                        **/
/************************************************************/

/*
**  The defines.
*/

/*+ Graph option flags. Their values must be equal
    to those defined in library.h and library_f.h  +*/

#define GRAPHQUOTIENTNONE           0x0000        /*+ No options set             +*/
#define GRAPHQUOTIENTNOCOMPACT      0x1000        /*+ Create a non-compact graph +*/

/*+ Prime number for hashing vertex numbers. +*/

#define GRAPHQUOTIENTHASHPRIME       17           /*+ Prime number +*/

/*
**  The type and structure definitions.
*/

/*+ A table made of such elements is used during
    coarsening to build the edge array of the new
    graph, after the labeling of the vertices.    +*/

typedef struct GraphQuotientHash_ {
  Gnum                      coarvertnum;          /*+ Origin vertex (i.e. pass) number +*/
  Gnum                      coarvertend;          /*+ Other end vertex number          +*/
  Gnum                      coaredgenum;          /*+ Number of corresponding edge     +*/
} GraphQuotientHash;
