/* Copyright 2019,2021,2024-2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : test_libmetis.c                         **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                Clement BARTHELEMY                      **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the libscotchmetis routines.            **/
/**                                                        **/
/**   DATES      : # Version 6.0  : from : 15 may 2019     **/
/**                                 to   : 19 may 2019     **/
/**                # Version 6.1  : from : 22 jun 2021     **/
/**                                 to   : 30 dec 2021     **/
/**                # Version 7.0  : from : 08 aug 2024     **/
/**                                 to   : 25 nov 2026     **/
/**                # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 31 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <math.h>
#include <stdio.h>
#if (((defined __STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)) || (defined HAVE_STDINT_H))
#include <stdint.h>
#endif /* (((defined __STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)) || (defined HAVE_STDINT_H)) */
#include <stdlib.h>
#include <string.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "scotch.h"
#include "metis.h"                                /* Our "metis.h" file */

/**************************************/
/*                                    */
/* The consistency checking routines. */
/*                                    */
/**************************************/

/* This routine checks that the produced
** permutation and inverse permutation are
** inverses of each other.
** It exits on error.
*/

static
void
checkOrder (
const SCOTCH_Num            baseval,
const SCOTCH_Num            vertnbr,
const SCOTCH_Num * const    permtab,
const SCOTCH_Num * const    peritab)
{
  SCOTCH_Num          vertnum;

  const SCOTCH_Num                  vertnnd = vertnbr + baseval;

  for (vertnum = 0; vertnum < vertnbr; vertnum ++) { /* Un-based traversal */
    SCOTCH_Num          perival;
    SCOTCH_Num          permval;

    permval = permtab[vertnum];
    if ((permval <  baseval) ||
        (permval >= vertnnd)) {
      SCOTCH_errorPrint ("checkOrder: invalid permutation value");
      exit (EXIT_FAILURE);
    }

    perival = peritab[vertnum];
    if ((perival <  baseval) ||
        (perival >= vertnnd)) {
      SCOTCH_errorPrint ("checkOrder: invalid inverse permutation value");
      exit (EXIT_FAILURE);
    }

    if (peritab[permval - baseval] != (vertnum + baseval)) {
      SCOTCH_errorPrint ("checkOrder: invalid permutation pair");
      exit (EXIT_FAILURE);
    }
  }
}

/* This routine checks that the produced
** partition is valid.
** It exits on error.
*/

static
void
checkPart (
const SCOTCH_Num            baseval,
const SCOTCH_Num            vertnbr,
const SCOTCH_Num * const    parttab,
const SCOTCH_Num            partnbr)
{
  SCOTCH_Num          vertnum;

  for (vertnum = 0; vertnum < vertnbr; vertnum ++) { /* Un-based traversal */
    SCOTCH_Num          partval;

    partval = parttab[vertnum];
    if ((partval <   baseval) ||
        (partval >= (baseval + partnbr))) {
      SCOTCH_errorPrint ("checkPart: invalid partition");
      exit (EXIT_FAILURE);
    }
  }
}

#if (SCOTCH_METIS_VERSION == 5)

/* This routine checks that, if the graph
** is connected, all parts of the produced
** partition are connected.
** It exits on error.
*/

static
void
checkConnected (
const SCOTCH_Graph * const  grafptr,
const SCOTCH_Num            baseval,
const SCOTCH_Num            vertnbr,
const SCOTCH_Num * const    parttab,              /*+ Based part array           +*/
const SCOTCH_Num            partnbr,
SCOTCH_Num * const          comptab)              /*+ Work array of size vertnbr +*/
{
  SCOTCH_Num          compnbr;
  SCOTCH_Num          pusenbr;                    /* Number of non-empty parts */
  SCOTCH_Num          vertnum;

  if (SCOTCH_graphConnected (grafptr, NULL, &compnbr, comptab) != 0) {
    SCOTCH_errorPrint ("checkConnected: cannot compute graph components");
    exit (EXIT_FAILURE);
  }
  if (compnbr != 1)                               /* Nothing can be guaranteed on disconnected graphs */
    return;

  for (vertnum = 0; vertnum < partnbr; vertnum ++) /* Use comptab to flag non-empty parts */
    comptab[vertnum] = 0;
  for (vertnum = 0, pusenbr = 0; vertnum < vertnbr; vertnum ++) {
    SCOTCH_Num          partnum;

    partnum = parttab[vertnum] - baseval;
    if (comptab[partnum] == 0) {
      comptab[partnum] = 1;
      pusenbr ++;
    }
  }

  if (SCOTCH_graphConnected (grafptr, parttab, &compnbr, comptab) != 0) { /* Part values need not be un-based */
    SCOTCH_errorPrint ("checkConnected: cannot compute part components");
    exit (EXIT_FAILURE);
  }
  if (compnbr != pusenbr) {
    SCOTCH_errorPrint ("checkConnected: parts are not connected (" SCOTCH_NUMSTRING " components for " SCOTCH_NUMSTRING " parts)", compnbr, pusenbr);
    exit (EXIT_FAILURE);
  }
}

#endif /* (SCOTCH_METIS_VERSION == 5) */

/* This routine checks that the widths, limits
** and formats of the integer and floating-point
** types provided by "metis.h" and "scotch.h"
** match the actual types. Widths must also be
** usable by the preprocessor.
** It exits on error.
*/

#if ((IDXTYPEWIDTH != 32) && (IDXTYPEWIDTH != 64))
#error "test_libmetis: invalid IDXTYPEWIDTH value"
#endif /* ((IDXTYPEWIDTH != 32) && (IDXTYPEWIDTH != 64)) */
#if (IDXTYPEWIDTH != (SCOTCH_NUMSIZE * 8))
#error "test_libmetis: IDXTYPEWIDTH does not match SCOTCH_NUMSIZE"
#endif /* (IDXTYPEWIDTH != (SCOTCH_NUMSIZE * 8)) */
#if ((SCOTCH_IDXSIZE != 4) && (SCOTCH_IDXSIZE != 8))
#error "test_libmetis: invalid SCOTCH_IDXSIZE value"
#endif /* ((SCOTCH_IDXSIZE != 4) && (SCOTCH_IDXSIZE != 8)) */
#if (REALTYPEWIDTH != 64)
#error "test_libmetis: invalid REALTYPEWIDTH value"
#endif /* (REALTYPEWIDTH != 64) */

static
void
checkTypes (void)
{
  char                strgtab[64];
  idx_t               idxval;
  real_t              realval;

  if (((sizeof (idx_t) * 8) != IDXTYPEWIDTH) ||
      ((sizeof (real_t) * 8) != REALTYPEWIDTH) ||
      (sizeof (SCOTCH_Num) != SCOTCH_NUMSIZE) ||
      (sizeof (SCOTCH_Idx) != SCOTCH_IDXSIZE)) {
    SCOTCH_errorPrint ("checkTypes: invalid type widths");
    exit (EXIT_FAILURE);
  }

  if ((IDX_MAX != SCOTCH_NUMMAX) ||
      (IDX_MIN != (- IDX_MAX - 1)) ||
      (iabs (IDX_MIN + 1) != IDX_MAX)) {
    SCOTCH_errorPrint ("checkTypes: invalid limits of idx_t");
    exit (EXIT_FAILURE);
  }

  sprintf (strgtab, "%" PRIDX, (idx_t) IDX_MIN);
  if ((sscanf (strgtab, "%" SCIDX, &idxval) != 1) ||
      (idxval != IDX_MIN) ||
      (strtoidx (strgtab, NULL, 10) != IDX_MIN)) {
    SCOTCH_errorPrint ("checkTypes: invalid formats of idx_t");
    exit (EXIT_FAILURE);
  }

  sprintf (strgtab, "%" PRREAL, (real_t) -1.5);
  if ((sscanf (strgtab, "%" SCREAL, &realval) != 1) ||
      (realval != -1.5) ||
      (strtoreal (strgtab, NULL) != -1.5) ||
      (rabs (realval) != 1.5) ||
      (REAL_MAX     != DBL_MAX) ||
      (REAL_MIN     != DBL_MIN) ||
      (REAL_EPSILON != DBL_EPSILON)) {
    SCOTCH_errorPrint ("checkTypes: invalid limits or formats of real_t");
    exit (EXIT_FAILURE);
  }
}

/*********************/
/*                   */
/* The main routine. */
/*                   */
/*********************/

int
main (
int                 argc,
char *              argv[])
{
  FILE *              fileptr;
  SCOTCH_Graph        grafdat;
  SCOTCH_Num          baseval;
  SCOTCH_Num          vertnbr;
  SCOTCH_Num *        verttab;
  SCOTCH_Num *        velotab;
  SCOTCH_Num *        edgetab;
  SCOTCH_Num *        edlotab;
  SCOTCH_Num          edgecut;
  SCOTCH_Num *        parttab;
  SCOTCH_Num *        peritab;
#if (SCOTCH_METIS_VERSION == 3)
  SCOTCH_Num          fwgtval;

  const SCOTCH_Num    foptval = 0;
#endif /* (SCOTCH_METIS_VERSION == 3) */
  const SCOTCH_Num    partnbr = 9;
#if (SCOTCH_METIS_VERSION == 5)
  const double        awgttab[9] = { 0.10, 0.10, 0.05, 0.10, 0.20, 0.30, 0.05, 0.05, 0.05 };
  const SCOTCH_Num    nconval = 1;
  const double        kbaltab[1] = { 1.05 };
  SCOTCH_Num          options[METIS_NOPTIONS];
#endif /* (SCOTCH_METIS_VERSION == 5) */

  SCOTCH_errorProg (argv[0]);

  if (argc != 2) {
    SCOTCH_errorPrint ("usage: %s graph_file", argv[0]);
    exit (EXIT_FAILURE);
  }

  checkTypes ();                                  /* Check types of "metis.h" and "scotch.h" */

  if (SCOTCH_graphInit (&grafdat) != 0) {         /* Initialize source graph */
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  if ((fileptr = fopen (argv[1], "r")) == NULL) {
    SCOTCH_errorPrint ("main: cannot open file (1)");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphLoad (&grafdat, fileptr, -1, 0) != 0) { /* Read source graph */
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  fclose (fileptr);

  SCOTCH_graphData (&grafdat, &baseval, &vertnbr, &verttab, NULL, &velotab, NULL, NULL, &edgetab, &edlotab);

  if (((parttab = malloc (vertnbr * sizeof (SCOTCH_Num))) == NULL) ||
      ((peritab = malloc (vertnbr * sizeof (SCOTCH_Num))) == NULL)) {
    SCOTCH_errorPrint ("main: out of memory");
    exit (EXIT_FAILURE);
  }

#if (SCOTCH_METIS_VERSION == 3)
  fwgtval = ((velotab != NULL) ? 2 : 0) +
            ((edlotab != NULL) ? 1 : 0);

  if (SCOTCHMETISNAMEC (METIS_PartGraphKway) (&vertnbr, verttab, edgetab, velotab, edlotab,
                                              &fwgtval, &baseval, &partnbr, &foptval, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V3_PartGraphKway");
    exit (EXIT_FAILURE);
  }

  checkPart (baseval, vertnbr, parttab, partnbr);

  if (SCOTCHMETISNAMEC (METIS_PartGraphRecursive) (&vertnbr, verttab, edgetab, velotab, edlotab,
                                                   &fwgtval, &baseval, &partnbr, &foptval, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V3_PartGraphRecursive");
    exit (EXIT_FAILURE);
  }

  checkPart (baseval, vertnbr, parttab, partnbr);

  fwgtval &= ~2;                                  /* Take vertex load array as communication volume array */
  if (SCOTCHMETISNAMEC (METIS_PartGraphVKway) (&vertnbr, verttab, edgetab, NULL, velotab,
                                               &fwgtval, &baseval, &partnbr, &foptval, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V3_PartGraphKway");
    exit (EXIT_FAILURE);
  }

  checkPart (baseval, vertnbr, parttab, partnbr);

  if (SCOTCHMETISNAMEC (METIS_EdgeND) (&vertnbr, verttab, edgetab, &baseval, &foptval, peritab, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V3_EdgeND");
    exit (EXIT_FAILURE);
  }

  checkOrder (baseval, vertnbr, parttab, peritab);

  if (SCOTCHMETISNAMEC (METIS_NodeND) (&vertnbr, verttab, edgetab, &baseval, &foptval, peritab, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V3_NodeND");
    exit (EXIT_FAILURE);
  }

  checkOrder (baseval, vertnbr, parttab, peritab);

  if (SCOTCHMETISNAMEC (METIS_NodeWND) (&vertnbr, verttab, edgetab, velotab, &baseval, &foptval, peritab, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V3_NodeWND");
    exit (EXIT_FAILURE);
  }

  checkOrder (baseval, vertnbr, parttab, peritab);
#endif /* (SCOTCH_METIS_VERSION == 3) */

#if (SCOTCH_METIS_VERSION == 5)
  SCOTCHMETISNAMEC (METIS_SetDefaultOptions) (options); /* MeTiS v5 handles graph base through the option array */
  options[METIS_OPTION_NUMBERING] = baseval;

  if (SCOTCHMETISNAMEC (METIS_PartGraphKway) (&vertnbr, &nconval, verttab, edgetab, velotab, NULL, edlotab,
                                              &partnbr, awgttab, kbaltab, options, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V5_PartGraphKway");
    exit (EXIT_FAILURE);
  }

  checkPart (baseval, vertnbr, parttab, partnbr);

  if (SCOTCHMETISNAMEC (METIS_PartGraphRecursive) (&vertnbr, &nconval, verttab, edgetab, velotab, NULL, edlotab,
                                                   &partnbr, awgttab, kbaltab, options, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V5_PartGraphRecursive");
    exit (EXIT_FAILURE);
  }

  checkPart (baseval, vertnbr, parttab, partnbr);

  options[METIS_OPTION_CONTIG] = 1;               /* Request connected parts */

  if (SCOTCHMETISNAMEC (METIS_PartGraphKway) (&vertnbr, &nconval, verttab, edgetab, velotab, NULL, edlotab,
                                              &partnbr, awgttab, kbaltab, options, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V5_PartGraphKway (contiguous)");
    exit (EXIT_FAILURE);
  }

  checkPart      (baseval, vertnbr, parttab, partnbr);
  checkConnected (&grafdat, baseval, vertnbr, parttab, partnbr, peritab);

  if (SCOTCHMETISNAMEC (METIS_PartGraphRecursive) (&vertnbr, &nconval, verttab, edgetab, velotab, NULL, edlotab,
                                                   &partnbr, awgttab, kbaltab, options, &edgecut, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V5_PartGraphRecursive (contiguous)");
    exit (EXIT_FAILURE);
  }

  checkPart      (baseval, vertnbr, parttab, partnbr);
  checkConnected (&grafdat, baseval, vertnbr, parttab, partnbr, peritab);

  if (SCOTCHMETISNAMEC (METIS_PartGraphKway) (&vertnbr, &nconval, verttab, edgetab, velotab, NULL, edlotab,
                                              &partnbr, NULL, kbaltab, options, &edgecut, parttab) != METIS_OK) { /* Uniform part weights */
    SCOTCH_errorPrint ("main: error in METIS_V5_PartGraphKway (contiguous, uniform)");
    exit (EXIT_FAILURE);
  }

  checkPart      (baseval, vertnbr, parttab, partnbr);
  checkConnected (&grafdat, baseval, vertnbr, parttab, partnbr, peritab);

  options[METIS_OPTION_CONTIG] = -1;              /* Back to default behavior */

  if (SCOTCHMETISNAMEC (METIS_NodeND) (&vertnbr, verttab, edgetab, velotab, options, peritab, parttab) != METIS_OK) {
    SCOTCH_errorPrint ("main: error in METIS_V5_NodeND");
    exit (EXIT_FAILURE);
  }

  checkOrder (baseval, vertnbr, parttab, peritab);
#endif /* (SCOTCH_METIS_VERSION == 5) */

  free (peritab);
  free (parttab);
  SCOTCH_graphExit (&grafdat);

  exit (EXIT_SUCCESS);
}
