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
/**   NAME       : test_scotch_graph_quotient.c            **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the sequential graph quotient           **/
/**                routines.                               **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 24 jan 2025     **/
/**                                 to   : 21 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <stdio.h>
#if (((defined __STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)) || (defined HAVE_STDINT_H))
#include <stdint.h>
#endif /* (((defined __STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)) || (defined HAVE_STDINT_H)) */
#include <stdlib.h>
#include <string.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "scotch.h"

/**************************************/
/*                                    */
/* The consistency checking routines. */
/*                                    */
/**************************************/

/* This routine checks that the given coarse
** graph is the quotient of the given fine
** graph with respect to the given fine-to-coarse
** array: same number of vertices, coarse vertex
** loads equal to the sums of fine vertex loads,
** and, for each coarse vertex, exactly one
** coarse edge per coarse neighbor, the load of
** which is the sum of the loads of the fine
** edges it merges (or their number if the fine
** graph has no edge loads).
** It returns:
** - 0   : if the coarse graph is consistent.
** - !0  : on error.
*/

static
int
checkQuotient (
const SCOTCH_Graph * const  finegrafptr,
const SCOTCH_Graph * const  coargrafptr,
const SCOTCH_Num * const    finecoartax,          /* Based fine-to-coarse array */
const SCOTCH_Num            coarvertnbr)
{
  SCOTCH_Num            baseval;
  SCOTCH_Num            finevertnbr;
  SCOTCH_Num            finevertnum;
  SCOTCH_Num *          fineverttax;
  SCOTCH_Num *          finevendtax;
  SCOTCH_Num *          finevelotax;
  SCOTCH_Num *          fineedgetax;
  SCOTCH_Num *          fineedlotax;
  SCOTCH_Num            coarbasval;
  SCOTCH_Num            coarvertnbr2;
  SCOTCH_Num            coarvertnum;
  SCOTCH_Num *          coarverttax;
  SCOTCH_Num *          coarvendtax;
  SCOTCH_Num *          coarvelotax;
  SCOTCH_Num *          coaredgetax;
  SCOTCH_Num *          coaredlotax;
  SCOTCH_Num *          frsttax;                  /* First fine vertex of each coarse vertex */
  SCOTCH_Num *          nexttax;                  /* Next fine vertex in coarse vertex list  */
  SCOTCH_Num *          edlotax;                  /* Expected load of coarse edge, per end   */
  SCOTCH_Num *          velotax;                  /* Expected load of coarse vertices        */
  int                   o;

  if (SCOTCH_graphCheck (coargrafptr) != 0) {
    SCOTCH_errorPrint ("checkQuotient: invalid coarse graph");
    return (1);
  }

  SCOTCH_graphData (finegrafptr, &baseval, &finevertnbr, &fineverttax, &finevendtax, &finevelotax, NULL,
                    NULL, &fineedgetax, &fineedlotax);
  SCOTCH_graphData (coargrafptr, &coarbasval, &coarvertnbr2, &coarverttax, &coarvendtax, &coarvelotax, NULL,
                    NULL, &coaredgetax, &coaredlotax);
  if ((coarbasval != baseval) || (coarvertnbr2 != coarvertnbr)) {
    SCOTCH_errorPrint ("checkQuotient: invalid coarse graph parameters");
    return (1);
  }
  if ((coarvelotax == NULL) || (coaredlotax == NULL)) {
    SCOTCH_errorPrint ("checkQuotient: missing coarse load arrays");
    return (1);
  }
  fineverttax -= baseval;
  finevendtax -= baseval;
  finevelotax  = (finevelotax != NULL) ? (finevelotax - baseval) : NULL;
  fineedgetax -= baseval;
  fineedlotax  = (fineedlotax != NULL) ? (fineedlotax - baseval) : NULL;
  coarverttax -= baseval;
  coarvendtax -= baseval;
  coarvelotax -= baseval;
  coaredgetax -= baseval;
  coaredlotax -= baseval;

  if ((frsttax = malloc ((coarvertnbr * 3 + finevertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) {
    SCOTCH_errorPrint ("checkQuotient: out of memory");
    return (1);
  }
  memset (frsttax, ~0, coarvertnbr * sizeof (SCOTCH_Num));
  edlotax = frsttax + coarvertnbr;                /* Load and vertex load arrays are contiguous */
  memset (edlotax, 0, coarvertnbr * 2 * sizeof (SCOTCH_Num));
  velotax  = edlotax + coarvertnbr - baseval;
  nexttax  = edlotax + (coarvertnbr * 2) - baseval;
  frsttax -= baseval;
  edlotax -= baseval;

  for (finevertnum = baseval; finevertnum < (finevertnbr + baseval); finevertnum ++) { /* Build lists of fine vertices */
    coarvertnum = finecoartax[finevertnum];
    nexttax[finevertnum] = frsttax[coarvertnum];
    frsttax[coarvertnum] = finevertnum;
    velotax[coarvertnum] += (finevelotax != NULL) ? finevelotax[finevertnum] : 1;
  }

  o = EXIT_FAILURE;                               /* Assume an error */

  for (coarvertnum = baseval; coarvertnum < (coarvertnbr + baseval); coarvertnum ++) {
    SCOTCH_Num          coaredgenum;

    if (coarvelotax[coarvertnum] != velotax[coarvertnum]) {
      SCOTCH_errorPrint ("checkQuotient: invalid vertex load");
      goto fail;
    }

    for (finevertnum = frsttax[coarvertnum]; finevertnum != ~0; finevertnum = nexttax[finevertnum]) { /* Accumulate expected edge loads */
      SCOTCH_Num          fineedgenum;

      for (fineedgenum = fineverttax[finevertnum]; fineedgenum < finevendtax[finevertnum]; fineedgenum ++) {
        SCOTCH_Num          coarvertend;

        coarvertend = finecoartax[fineedgetax[fineedgenum]];
        if (coarvertend != coarvertnum)           /* If edge is not merged in coarse vertex */
          edlotax[coarvertend] += (fineedlotax != NULL) ? fineedlotax[fineedgenum] : 1;
      }
    }

    for (coaredgenum = coarverttax[coarvertnum]; coaredgenum < coarvendtax[coarvertnum]; coaredgenum ++) {
      SCOTCH_Num          coarvertend;

      coarvertend = coaredgetax[coaredgenum];
      if (edlotax[coarvertend] == 0) {            /* If edge does not exist or is duplicated */
        SCOTCH_errorPrint ("checkQuotient: extra coarse edge");
        goto fail;
      }
      if (edlotax[coarvertend] != coaredlotax[coaredgenum]) {
        SCOTCH_errorPrint ("checkQuotient: invalid edge load");
        goto fail;
      }
      edlotax[coarvertend] = 0;                   /* Edge has been accounted for */
    }

    for (finevertnum = frsttax[coarvertnum]; finevertnum != ~0; finevertnum = nexttax[finevertnum]) { /* Check that all edges have been found */
      SCOTCH_Num          fineedgenum;

      for (fineedgenum = fineverttax[finevertnum]; fineedgenum < finevendtax[finevertnum]; fineedgenum ++) {
        if (edlotax[finecoartax[fineedgetax[fineedgenum]]] != 0) {
          SCOTCH_errorPrint ("checkQuotient: missing coarse edge");
          goto fail;
        }
      }
    }
  }
  o = EXIT_SUCCESS;                               /* Everything went well */

fail:
  free (frsttax + baseval);

  return (o);
}

/* This routine checks that two coarse
** graphs are identical, i.e. that their
** adjacency arrays and loads are the same,
** vertex by vertex, in the same order.
** It returns:
** - 0   : if the graphs are identical.
** - !0  : on error.
*/

static
int
checkGraphSame (
const SCOTCH_Graph * const  grf0ptr,
const SCOTCH_Graph * const  grf1ptr)
{
  SCOTCH_Num            baseval;
  SCOTCH_Num            vertnbr[2];
  SCOTCH_Num            vertnum;
  SCOTCH_Num *          verttab[2];
  SCOTCH_Num *          vendtab[2];
  SCOTCH_Num *          velotab[2];
  SCOTCH_Num *          edgetab[2];
  SCOTCH_Num *          edlotab[2];

  SCOTCH_graphData (grf0ptr, &baseval, &vertnbr[0], &verttab[0], &vendtab[0], &velotab[0], NULL, NULL, &edgetab[0], &edlotab[0]);
  SCOTCH_graphData (grf1ptr, NULL,     &vertnbr[1], &verttab[1], &vendtab[1], &velotab[1], NULL, NULL, &edgetab[1], &edlotab[1]);
  if (vertnbr[0] != vertnbr[1])
    return (1);

  for (vertnum = 0; vertnum < vertnbr[0]; vertnum ++) {
    SCOTCH_Num          degrval;

    degrval = vendtab[0][vertnum] - verttab[0][vertnum];
    if ((degrval != (vendtab[1][vertnum] - verttab[1][vertnum])) ||
        (velotab[0][vertnum] != velotab[1][vertnum]) ||
        (memcmp (edgetab[0] + verttab[0][vertnum] - baseval, edgetab[1] + verttab[1][vertnum] - baseval, degrval * sizeof (SCOTCH_Num)) != 0) ||
        (memcmp (edlotab[0] + verttab[0][vertnum] - baseval, edlotab[1] + verttab[1][vertnum] - baseval, degrval * sizeof (SCOTCH_Num)) != 0))
      return (1);
  }

  return (0);
}

/* This routine computes the quotient of the
** given fine graph, possibly within a context
** with the given number of threads and
** deterministic flag, and checks the result.
** It returns:
** - 0   : if the quotient graph is consistent.
** - !0  : on error.
*/

static
int
testQuotient (
SCOTCH_Graph * const        finegrafptr,
const SCOTCH_Num            coarvertnbr,
SCOTCH_Num * const          finecoartab,
const int                   thrdnbr,              /* Number of threads; 0 for default context */
const int                   deteval,              /* Deterministic flag                       */
SCOTCH_Graph * const        coargrafptr)          /* Initialized graph to fill                */
{
  SCOTCH_Context        contdat;
  SCOTCH_Graph          cfingrafdat;              /* Context-bound fine graph */
  SCOTCH_Num            baseval;
  int                   o;

  SCOTCH_graphData (finegrafptr, &baseval, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

  if (thrdnbr == 0) {                             /* If default context */
    if (SCOTCH_graphQuotient (finegrafptr, coarvertnbr, finecoartab, coargrafptr) != 0) {
      SCOTCH_errorPrint ("testQuotient: cannot compute quotient graph (1)");
      return (1);
    }
    return (checkQuotient (finegrafptr, coargrafptr, finecoartab - baseval, coarvertnbr));
  }

  o = EXIT_FAILURE;                               /* Assume an error */
  SCOTCH_contextInit (&contdat);
  if ((SCOTCH_contextThreadSpawn (&contdat, thrdnbr, NULL) != 0) ||
      (SCOTCH_contextOptionSetNum (&contdat, SCOTCH_OPTIONNUMDETERMINISTIC, deteval) != 0) ||
      (SCOTCH_contextBindGraph (&contdat, finegrafptr, &cfingrafdat) != 0)) {
    SCOTCH_errorPrint ("testQuotient: cannot initialize context");
    SCOTCH_contextExit (&contdat);
    return (1);
  }

  if (SCOTCH_graphQuotient (&cfingrafdat, coarvertnbr, finecoartab, coargrafptr) != 0)
    SCOTCH_errorPrint ("testQuotient: cannot compute quotient graph (2)");
  else
    o = checkQuotient (finegrafptr, coargrafptr, finecoartab - baseval, coarvertnbr);

  SCOTCH_graphExit   (&cfingrafdat);
  SCOTCH_contextExit (&contdat);

  return (o);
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
  SCOTCH_Num          baseval;                    /* Base value                */
  SCOTCH_Graph        finegrafdat;                /* Fine graph                */
  SCOTCH_Num          finevertnbr;                /* Number of fine vertices   */
  SCOTCH_Num          finevertnum;
  SCOTCH_Num *        finecoartab;                /* Fine to coarse array      */
  SCOTCH_Graph        coargraftab[2];             /* Coarse graphs             */
  SCOTCH_Num          coarvertnbr;                /* Number of coarse vertices */
  SCOTCH_Num          coarvertnum;
  SCOTCH_Num          coaredgenbr;                /* Number of coarse edges    */
  FILE *              fileptr;
  int                 thrdnbr;
  int                 o;

  SCOTCH_errorProg (argv[0]);

  if ((argc < 3) || (argc > 4)) {
    SCOTCH_errorPrint ("usage: %s graph_file number_of_quotient_vertices [number_of_threads]", argv[0]);
    exit (EXIT_FAILURE);
  }

  coarvertnbr = atoi (argv[2]);                   /* Get number of coarse vertices */
  thrdnbr     = (argc > 3) ? atoi (argv[3]) : 4;
  if ((coarvertnbr < 1) || (thrdnbr < 1)) {
    SCOTCH_errorPrint ("main: invalid parameters (1)");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphInit (&finegrafdat) != 0) {     /* Initialize fine source graph */
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  if ((fileptr = fopen (argv[1], "r")) == NULL) { /* Open fine graph file */
    SCOTCH_errorPrint ("main: cannot open file");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphLoad (&finegrafdat, fileptr, -1, 0) != 0) { /* Read fine source graph */
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  fclose (fileptr);

  SCOTCH_graphData (&finegrafdat, &baseval, &finevertnbr, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

  if (coarvertnbr > finevertnbr) {                /* Coarse vertices must not be empty */
    SCOTCH_errorPrint ("main: invalid parameters (2)");
    exit (EXIT_FAILURE);
  }

  if ((finecoartab = malloc ((finevertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) {
    SCOTCH_errorPrint ("main: out of memory");
    exit (EXIT_FAILURE);
  }

  intRandInit (&intranddat);                      /* Initialize random generator */

  coarvertnum = coarvertnbr - 1;
  for (finevertnum = 0; finevertnum < finevertnbr; finevertnum ++) {
    if (coarvertnum >= 0)
      finecoartab[finevertnum] = (coarvertnum --) + baseval; /* Ensure that we have at least one finevertnum per coarvertnum */
    else
      finecoartab[finevertnum] = intRandVal (&intranddat, coarvertnbr) + baseval;
  }

  o = 0;
  SCOTCH_graphInit (&coargraftab[0]);
  if (testQuotient (&finegrafdat, coarvertnbr, finecoartab, 0, 0, &coargraftab[0]) != 0) { /* Default context */
    SCOTCH_errorPrint ("main: invalid quotient graph (1)");
    o = EXIT_FAILURE;
  }
  else {
    SCOTCH_graphSize (&coargraftab[0], &coarvertnbr, &coaredgenbr);
    printf ("Coarse graph has " SCOTCH_NUMSTRING " vertices and " SCOTCH_NUMSTRING " edges\n",
            coarvertnbr, coaredgenbr);
    printf ("Graph coarsened with a ratio of %lg\n", (double) coarvertnbr / (double) finevertnbr);
  }
  SCOTCH_graphExit (&coargraftab[0]);

  SCOTCH_graphInit (&coargraftab[0]);
  if (testQuotient (&finegrafdat, coarvertnbr, finecoartab, thrdnbr, 0, &coargraftab[0]) != 0) { /* Multi-threaded */
    SCOTCH_errorPrint ("main: invalid quotient graph (2)");
    o = EXIT_FAILURE;
  }
  SCOTCH_graphExit (&coargraftab[0]);

  SCOTCH_graphInit (&coargraftab[0]);
  SCOTCH_graphInit (&coargraftab[1]);
  if ((testQuotient (&finegrafdat, coarvertnbr, finecoartab, thrdnbr, 1, &coargraftab[0]) != 0) || /* Deterministic, twice */
      (testQuotient (&finegrafdat, coarvertnbr, finecoartab, thrdnbr, 1, &coargraftab[1]) != 0)) {
    SCOTCH_errorPrint ("main: invalid quotient graph (3)");
    o = EXIT_FAILURE;
  }
  else if (checkGraphSame (&coargraftab[0], &coargraftab[1]) != 0) {
    SCOTCH_errorPrint ("main: deterministic quotient graphs differ");
    o = EXIT_FAILURE;
  }
  SCOTCH_graphExit (&coargraftab[1]);
  SCOTCH_graphExit (&coargraftab[0]);

  SCOTCH_graphExit (&finegrafdat);
  free (finecoartab);

  exit (o);
}
