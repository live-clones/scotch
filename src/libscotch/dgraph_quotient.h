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
/**                                                        **/
/**   FUNCTION   : This file contains the data declara -   **/
/**                tions for the distributed quotienting   **/
/**                routine.                                **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 feb 2025     **/
/**                                 to   : 06 oct 2026     **/
/**                                                        **/
/************************************************************/

/*+ Prime number for hashing vertex numbers. +*/

#define DGRAPHQUOTIENTHASHPRIME     17            /*+ Prime number +*/

/*
** The type and structure definitions.
*/

#ifdef SCOTCH_DGRAPH_QUOTIENT

typedef struct DGraphQuotientHash_ {
  Gnum                      coarvertlocnum;       /*+ Origin vertex (i.e. pass) number +*/
  Gnum                      coarvertlocend;       /*+ Other end vertex number          +*/
  Gnum                      coaredgelocnum;       /*+ Number of corresponding edge     +*/
} DGraphQuotientHash;

#endif /* SCOTCH_DGRAPH_QUOTIENT */

/*
** The function prototypes.
*/

int                         dgraphQuotient      (Dgraph * restrict const, Dgraph * restrict const, const Gnum * restrict const, const Gnum, Context * restrict const);
