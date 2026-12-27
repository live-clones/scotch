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
/**   NAME       : test_scotch_graph_map_cn.c              **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the part reconnection mapping method.   **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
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

#define TEST_THRDMAX                4             /* Maximum number of threads to test */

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
  SCOTCH_Graph        grafdat;
  SCOTCH_Strat        stradat;
  SCOTCH_Num          vertnbr;
  SCOTCH_Num          vertnum;
  SCOTCH_Num *        velotab;
  SCOTCH_Num *        parotab;                    /* Old (scrambled) mapping                 */
  SCOTCH_Num *        parttab;                    /* Reconnected mapping                     */
  SCOTCH_Num *        partreftab;                 /* Reference mapping, with a single thread */
  SCOTCH_Num *        pfixtab;                    /* Fixed vertex array                      */
  SCOTCH_Num *        compoldtab;                 /* Components of old mapping               */
  SCOTCH_Num *        compnewtab;                 /* Components of new mapping               */
  SCOTCH_Num *        workloadtab;                /* Loads of components of old mapping      */
  SCOTCH_Num *        workflagtab;                /* Flags of components of old mapping      */
  SCOTCH_Num          compnbr;
  FILE *              fileptr;
  int                 casenum;
  int                 o;

  static const SCOTCH_Num       archwghttab[7] = { 1, 2, 3, 1, 1, 5, 1 };

  SCOTCH_errorProg (argv[0]);

  if (argc != 2) {
    SCOTCH_errorPrint ("usage: %s graph_file", argv[0]);
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphInit (&grafdat) != 0) {
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  if ((fileptr = fopen (argv[1], "r")) == NULL) {
    SCOTCH_errorPrint ("main: cannot open file");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphLoad (&grafdat, fileptr, -1, 0) != 0) {
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  fclose (fileptr);

  SCOTCH_graphData (&grafdat, NULL, &vertnbr, NULL, NULL, &velotab, NULL, NULL, NULL, NULL);

  if (((parotab     = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((parttab     = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((partreftab  = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((pfixtab     = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((compoldtab  = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((compnewtab  = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((workloadtab = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((workflagtab = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL)) {
    SCOTCH_errorPrint ("main: out of memory");
    exit (EXIT_FAILURE);
  }

  SCOTCH_stratInit (&stradat);
  if (SCOTCH_stratGraphMap (&stradat, "cn") != 0) { /* Copy old mapping, then reconnect parts */
    SCOTCH_errorPrint ("main: cannot build strategy");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphConnected (&grafdat, NULL, &compnbr, compoldtab) != 0) {
    SCOTCH_errorPrint ("main: cannot compute graph components");
    exit (EXIT_FAILURE);
  }
  printf ("Graph has " SCOTCH_NUMSTRING " connected component(s)\n", compnbr);

  o = 0;
  for (casenum = 0; casenum < 8; casenum ++) {    /* For all test cases */
    SCOTCH_Arch         archdat;
    SCOTCH_Num          partnbr;                  /* Number of parts                      */
    SCOTCH_Num          fixdval;                  /* Frequency of fixed vertices, if any  */
    SCOTCH_Num          compoldnbr;
    SCOTCH_Num          compnewnbr;
    SCOTCH_Num          partusenbr;               /* Number of parts in use               */
    SCOTCH_Num          vertmovnbr;
    SCOTCH_Num          compnum;
    int                 thrdnbr;

    partnbr = ((casenum & 1) != 0) ? 7 : 5;
    fixdval = ((casenum & 4) != 0) ? 50 : 0;

    SCOTCH_archInit (&archdat);
    if ((((casenum & 1) != 0) ? SCOTCH_archCmpltw (&archdat, partnbr, archwghttab) : SCOTCH_archCmplt (&archdat, partnbr)) != 0) {
      SCOTCH_errorPrint ("main: cannot build architecture");
      exit (EXIT_FAILURE);
    }

    for (vertnum = 0; vertnum < vertnbr; vertnum ++) { /* Build scrambled old mapping: blocks with islands */
      parotab[vertnum] = (vertnum * partnbr) / vertnbr;
      if ((vertnum % 97) < 3)
        parotab[vertnum] = (SCOTCH_Num) ((((unsigned long) vertnum) * 2654435761UL) % (unsigned long) partnbr);
      if (((casenum & 2) != 0) && ((vertnum % 13) == 0))
        parotab[vertnum] = (parotab[vertnum] + 1) % partnbr;
      pfixtab[vertnum] = ((fixdval > 0) && ((vertnum % fixdval) == 1)) ? parotab[vertnum] : -1;
    }

    for (thrdnbr = 1; thrdnbr <= TEST_THRDMAX; thrdnbr ++) { /* For all numbers of threads */
      SCOTCH_Context      contdat;
      SCOTCH_Graph        cgrfdat;                /* Context graph */

      SCOTCH_contextInit (&contdat);
      if (SCOTCH_contextThreadSpawn (&contdat, thrdnbr, NULL) != 0) { /* If threads not available, skip test */
        SCOTCH_contextExit (&contdat);
        continue;
      }
      SCOTCH_graphInit (&cgrfdat);
      if (SCOTCH_contextBindGraph (&contdat, &grafdat, &cgrfdat) != 0) {
        SCOTCH_errorPrint ("main: cannot bind context");
        exit (EXIT_FAILURE);
      }

      memcpy (parttab, pfixtab, vertnbr * sizeof (SCOTCH_Num));
      if (((fixdval > 0)
           ? SCOTCH_graphRemapFixed (&cgrfdat, &archdat, parotab, 1.0, NULL, &stradat, parttab)
           : SCOTCH_graphRemap      (&cgrfdat, &archdat, parotab, 1.0, NULL, &stradat, parttab)) != 0) {
        SCOTCH_errorPrint ("main: cannot compute mapping (case %d, %d thread(s))", casenum, thrdnbr);
        o = 1;
      }
      else if (thrdnbr == 1)
        memcpy (partreftab, parttab, vertnbr * sizeof (SCOTCH_Num));
      else if (memcmp (partreftab, parttab, vertnbr * sizeof (SCOTCH_Num)) != 0) {
        SCOTCH_errorPrint ("main: result depends on number of threads (case %d, %d threads)", casenum, thrdnbr);
        o = 1;
      }

      SCOTCH_graphExit   (&cgrfdat);
      SCOTCH_contextExit (&contdat);
    }

    if ((SCOTCH_graphConnected (&grafdat, parotab,    &compoldnbr, compoldtab) != 0) ||
        (SCOTCH_graphConnected (&grafdat, partreftab, &compnewnbr, compnewtab) != 0)) {
      SCOTCH_errorPrint ("main: cannot compute part components");
      exit (EXIT_FAILURE);
    }

    memset (workloadtab, 0, compoldnbr * sizeof (SCOTCH_Num));
    memset (workflagtab, 0, compoldnbr * sizeof (SCOTCH_Num));
    for (vertnum = 0; vertnum < vertnbr; vertnum ++) { /* Compute loads of old components, and flag those with fixed vertices */
      workloadtab[compoldtab[vertnum]] += (velotab != NULL) ? velotab[vertnum] : 1;
      if (pfixtab[vertnum] >= 0)
        workflagtab[compoldtab[vertnum]] = 1;
    }
    for (compnum = 0; compnum < partnbr; compnum ++) /* Use parttab to record heaviest old component of every part */
      parttab[compnum] = -1;
    for (vertnum = 0; vertnum < vertnbr; vertnum ++) {
      SCOTCH_Num          partnum;
      SCOTCH_Num          compbst;

      partnum = parotab[vertnum];
      compnum = compoldtab[vertnum];
      compbst = parttab[partnum];
      if ((compbst < 0) ||
          (workloadtab[compnum] > workloadtab[compbst]) ||
          ((workloadtab[compnum] == workloadtab[compbst]) && (compnum < compbst)))
        parttab[partnum] = compnum;
    }

    for (vertnum = 0, partusenbr = vertmovnbr = 0; vertnum < vertnbr; vertnum ++) {
      compnum = compoldtab[vertnum];
      if (partreftab[vertnum] != parotab[vertnum]) {
        vertmovnbr ++;
        if ((workflagtab[compnum] != 0) || (parttab[parotab[vertnum]] == compnum)) {
          SCOTCH_errorPrint ("main: vertex of kept component moved (case %d)", casenum);
          o = 1;
          break;
        }
      }
      if ((pfixtab[vertnum] >= 0) && (partreftab[vertnum] != pfixtab[vertnum])) {
        SCOTCH_errorPrint ("main: fixed vertex moved (case %d)", casenum);
        o = 1;
        break;
      }
    }
    memset (workloadtab, 0, partnbr * sizeof (SCOTCH_Num));
    for (vertnum = 0; vertnum < vertnbr; vertnum ++) { /* Count parts in use */
      if (workloadtab[partreftab[vertnum]] == 0) {
        workloadtab[partreftab[vertnum]] = 1;
        partusenbr ++;
      }
    }

    printf ("Case %d: " SCOTCH_NUMSTRING " part component(s) reconnected into " SCOTCH_NUMSTRING " for " SCOTCH_NUMSTRING " part(s), " SCOTCH_NUMSTRING " vertices moved\n",
            casenum, compoldnbr, compnewnbr, partusenbr, vertmovnbr);

    if ((compnbr == 1) && (fixdval == 0) && (compnewnbr != partusenbr)) { /* Connected graph without fixed vertices: all parts must be connected */
      SCOTCH_errorPrint ("main: parts not reconnected (case %d)", casenum);
      o = 1;
    }

    SCOTCH_archExit (&archdat);
  }

  SCOTCH_stratExit (&stradat);

  for (casenum = 0; casenum < 2; casenum ++) {    /* Check the SCOTCH_STRATCONNECTED flag of strategy builders */
    SCOTCH_Num          compnewnbr;

    SCOTCH_stratInit (&stradat);
    if (((casenum == 0)
         ? SCOTCH_stratGraphMapBuild     (&stradat, SCOTCH_STRATCONNECTED, 7, 0.05)
         : SCOTCH_stratGraphClusterBuild (&stradat, SCOTCH_STRATCONNECTED, 100, 0.5, 0.05)) != 0) {
      SCOTCH_errorPrint ("main: cannot build connected strategy (%d)", casenum);
      exit (EXIT_FAILURE);
    }

    if (casenum == 0) {                           /* Partition graph with connected strategy */
      if (SCOTCH_graphPart (&grafdat, 7, &stradat, partreftab) != 0) {
        SCOTCH_errorPrint ("main: cannot compute connected partition");
        o = 1;
      }
      else if (SCOTCH_graphConnected (&grafdat, partreftab, &compnewnbr, compnewtab) != 0) {
        SCOTCH_errorPrint ("main: cannot compute part components");
        exit (EXIT_FAILURE);
      }
      else {
        printf ("Connected strategy: " SCOTCH_NUMSTRING " part component(s)\n", compnewnbr);
        if ((compnbr == 1) && (compnewnbr > 7)) { /* Connected graph: at most one component per part */
          SCOTCH_errorPrint ("main: parts of connected strategy are not connected");
          o = 1;
        }
      }
    }
    SCOTCH_stratExit (&stradat);
  }

  free (workflagtab);
  free (workloadtab);
  free (compnewtab);
  free (compoldtab);
  free (pfixtab);
  free (partreftab);
  free (parttab);
  free (parotab);
  SCOTCH_graphExit (&grafdat);

  exit ((o == 0) ? EXIT_SUCCESS : EXIT_FAILURE);
}
