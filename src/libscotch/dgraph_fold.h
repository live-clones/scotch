/* Copyright 2006,2008,2009,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : dgraph_fold.h                           **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : These lines are the data declarations   **/
/**                for the distributed source graph        **/
/**                folding routines.                       **/
/**                                                        **/
/**                # Version 5.0  : from : 06 sep 2006     **/
/**                                 to   : 06 sep 2006     **/
/**                # Version 5.1  : from : 31 dec 2008     **/
/**                                 to   : 01 jan 2009     **/
/**                # Version 7.0  : from : 08 sep 2026     **/
/**                                 to   : 08 sep 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines.
*/

/* Slot indices used for point-to-point folding
   communications. First slot indices are used
   incrementally for communications that do not
   require to wait for further processing upon
   reception: all sends for all kinds of senders,
   and two kinds of data for pure receivers:
   the first one for vnumloctab, and the second
   one for the accompanying data.                 */

typedef enum DgraphFoldTag_ {
  DGRAPHFOLDTAGESIZ = 2,                          /*+ Edge size message  +*/
  DGRAPHFOLDTAGVERT,                              /*+ vertloctab message +*/
  DGRAPHFOLDTAGVELO,                              /*+ veloloctab message +*/
  DGRAPHFOLDTAGEDGE,                              /*+ edgeloctab message +*/
  DGRAPHFOLDTAGEDLO,                              /*+ edgeloctab message +*/
  DGRAPHFOLDTAGNBR                                /*+ Number of tags     +*/
} DgraphFoldTag;
