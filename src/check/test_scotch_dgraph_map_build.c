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
/**   NAME       : test_scotch_dgraph_map_build.c          **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_dgraphMapBuild() routine.    **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 09 mar 2026     **/
/**                                 to   : 09 mar 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <mpi.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "scotch.h"
#include "ptscotch.h"

/*
**  The type and structure definitions.
*/

typedef struct MappingStat_ {
  SCOTCH_Num                tgtnbr;
  SCOTCH_Num                mapnbr;
  SCOTCH_Num                mapmin;
  SCOTCH_Num                mapmax;
  double                    mapavg;
  double                    mapdlt;
  SCOTCH_Num                ngbsum;
  SCOTCH_Num                ngbmin;
  SCOTCH_Num                ngbmax;
  SCOTCH_Num                cdstmax;
  SCOTCH_Num                cdsttab[256];
  SCOTCH_Num                cmlosum;
  SCOTCH_Num                cmdisum;
  SCOTCH_Num                cmexsum;
} MappingStat;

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
  MPI_Comm            proccomm;
  int                 procglbnbr;                 /* Number of processes sharing graph data */
  int                 proclocnum;                 /* Number of this process                 */
  SCOTCH_Arch         archdat;
  SCOTCH_Strat        stradat;
  SCOTCH_Num          vertglbnbr;
  SCOTCH_Num          vertlocnbr;
  SCOTCH_Num *        partloctab[2];              /* Manual and computed partloctab         */
  SCOTCH_Dgraph       srcgrafdat;
  SCOTCH_Dmapping     mapptab[2];                 /* Manual mapping and computed mapping    */
  SCOTCH_Num          cdstnum;
  MappingStat         stattab[2];
  FILE *              fileptr;
#ifdef SCOTCH_PTHREAD
  int                 thrdreqlvl;
  int                 thrdprolvl;
#endif /* SCOTCH_PTHREAD */

  SCOTCH_errorProg (argv[0]);

#ifdef SCOTCH_PTHREAD
  thrdreqlvl = MPI_THREAD_MULTIPLE;
  if (MPI_Init_thread (&argc, &argv, thrdreqlvl, &thrdprolvl) != MPI_SUCCESS)
    SCOTCH_errorPrint ("main: cannot initialize (1)");
#else /* SCOTCH_PTHREAD */
  if (MPI_Init (&argc, &argv) != MPI_SUCCESS)
    SCOTCH_errorPrint ("main: cannot initialize (2)");
#endif /* SCOTCH_PTHREAD */

  if (argc != 2)
    SCOTCH_errorPrint ("usage: %s graph_file", argv[0]);

  proccomm = MPI_COMM_WORLD;
  MPI_Comm_size (proccomm, &procglbnbr);          /* Get communicator data */
  MPI_Comm_rank (proccomm, &proclocnum);

#ifdef SCOTCH_CHECK_NOAUTO
  fprintf (stderr, "Proc %2d of %2d, pid %d\n", proclocnum, procglbnbr, getpid ());

  if (proclocnum == 0) {                          /* Synchronize on keybord input */
    char                c;

    printf ("Waiting for key press...\n");
    scanf  ("%c", &c);
  }
#endif /* SCOTCH_CHECK_NOAUTO */

  if (MPI_Barrier (proccomm) != MPI_SUCCESS)      /* Synchronize for debug */
    SCOTCH_errorPrint ("main: communication error (1)");

  if (SCOTCH_dgraphInit (&srcgrafdat, proccomm) != 0) /* Initialize source graph */
    SCOTCH_errorPrint ("main: cannot initialize source graph");

  fileptr = NULL;
  if ((proclocnum == 0) &&
      ((fileptr = fopen (argv[1], "r")) == NULL))
    SCOTCH_errorPrint ("main: cannot open graph file");

  if (SCOTCH_dgraphLoad (&srcgrafdat, fileptr, -1, 0) != 0)
    SCOTCH_errorPrint ("main: cannot load source graph");

  if (SCOTCH_dgraphCheck (&srcgrafdat) != 0)
    SCOTCH_errorPrint ("main: invalid source graph");

  if (MPI_Barrier (proccomm) != MPI_SUCCESS)      /* Synchronize for debug */
    SCOTCH_errorPrint ("main: communication error (2)");

  SCOTCH_dgraphSize (&srcgrafdat, &vertglbnbr, &vertlocnbr, NULL, NULL);

  if ((partloctab[0] = malloc (vertlocnbr * sizeof (SCOTCH_Num))) == NULL)
    SCOTCH_errorPrint ("main: cannot allocate part array (1)");

  if ((partloctab[1] = malloc (vertlocnbr * sizeof (SCOTCH_Num))) == NULL)
    SCOTCH_errorPrint ("main: cannot allocate part array (2)");

  SCOTCH_archInit  (&archdat);
  SCOTCH_archCmplt (&archdat, procglbnbr);

  if (SCOTCH_dgraphMapInit (&srcgrafdat, &mapptab[0], &archdat, NULL) != 0)
    SCOTCH_errorPrint ("main: cannot initialize distributed mapping (1)");

  SCOTCH_stratInit (&stradat);
  if (SCOTCH_dgraphMapInit (&srcgrafdat, &mapptab[1], &archdat, partloctab[1]) != 0)
    SCOTCH_errorPrint ("main: cannot initialize distributed mapping (2)");

  SCOTCH_dgraphMapCompute (&srcgrafdat, &mapptab[1], &stradat);

  memcpy (partloctab[0], partloctab[1], vertlocnbr * sizeof (SCOTCH_Num)); /* Copy computed partition */

  if (SCOTCH_dgraphMapBuild (&srcgrafdat, &mapptab[0], partloctab[0]) != 0)
    SCOTCH_errorPrint ("main: cannot build distributed mapping");

  if (SCOTCH_dgraphMapStat (&srcgrafdat, &mapptab[0], &stattab[0].tgtnbr, &stattab[0].mapnbr,
                            &stattab[0].mapmin, &stattab[0].mapmax, &stattab[0].mapavg, &stattab[0].mapdlt,
                            &stattab[0].ngbsum, &stattab[0].ngbmin, &stattab[0].ngbmax,
                            &stattab[0].cdstmax, stattab[0].cdsttab,
                            &stattab[0].cmlosum, &stattab[0].cmdisum, &stattab[0].cmexsum) != 0)
    errorPrint ("main: cannot compute statistics (1)");

  if (SCOTCH_dgraphMapStat (&srcgrafdat, &mapptab[1], &stattab[1].tgtnbr, &stattab[1].mapnbr,
                            &stattab[1].mapmin, &stattab[1].mapmax, &stattab[1].mapavg, &stattab[1].mapdlt,
                            &stattab[1].ngbsum, &stattab[1].ngbmin, &stattab[1].ngbmax,
                            &stattab[1].cdstmax, stattab[1].cdsttab,
                            &stattab[1].cmlosum, &stattab[1].cmdisum, &stattab[1].cmexsum) != 0)
    errorPrint ("main: cannot compute statistics (2)");

  if ((stattab[0].tgtnbr  != stattab[1].tgtnbr)  ||
      (stattab[0].mapnbr  != stattab[1].mapnbr)  ||
      (stattab[0].mapmin  != stattab[1].mapmin)  ||
      (stattab[0].mapmax  != stattab[1].mapmax)  ||
      (stattab[0].mapavg  != stattab[1].mapavg)  ||
      (stattab[0].mapdlt  != stattab[1].mapdlt)  ||
      (stattab[0].ngbsum  != stattab[1].ngbsum)  ||
      (stattab[0].ngbmin  != stattab[1].ngbmin)  ||
      (stattab[0].ngbmax  != stattab[1].ngbmax)  ||
      (stattab[0].cdstmax != stattab[1].cdstmax) ||
      (stattab[0].cmlosum != stattab[1].cmlosum) ||
      (stattab[0].cmdisum != stattab[1].cmdisum) ||
      (stattab[0].cmexsum != stattab[1].cmexsum))
    SCOTCH_errorPrint ("main: statistics do not match (1)");

  for (cdstnum = 0; cdstnum < 256; cdstnum ++) {
    if (stattab[0].cdsttab[cdstnum] != stattab[1].cdsttab[cdstnum]) {
      SCOTCH_errorPrint ("main: statistics do not match (2)");
      break;                                      /* Abort at first error message */
    }
  }

  SCOTCH_dgraphMapExit (&srcgrafdat, &mapptab[1]);
  SCOTCH_dgraphMapExit (&srcgrafdat, &mapptab[0]);
  SCOTCH_dgraphExit    (&srcgrafdat);
  SCOTCH_stratExit     (&stradat);
  SCOTCH_archExit      (&archdat);

  free (partloctab[0]);
  free (partloctab[1]);

  MPI_Finalize ();
  exit         (EXIT_SUCCESS);
}
