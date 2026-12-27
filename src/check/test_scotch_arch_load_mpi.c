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
/**   NAME       : test_scotch_arch_load_mpi.c             **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_archLoadMpi() routine.       **/
/**                                                        **/
/**   DATES      : # Version 7.0  : from : 27 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <mpi.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "ptscotch.h"

#include "test_ptscotch_error_capture.c"          /* Capture expected errors */

/* This routine loads the architecture of the
** given stream on all processes, and checks
** that the outcome is the expected one on all
** of them and, on success, that every process
** got the same architecture as the reference.
** It returns:
** - 0   : if the outcome is the expected one.
** - !0  : else.
*/

static
int
testLoad (
FILE * const                stream,               /*+ Stream of process, or NULL    +*/
const int                   expeval,              /*+ Expected result: 0 if success +*/
const SCOTCH_Arch * const   archref,              /*+ Reference architecture        +*/
MPI_Comm                    proccomm,             /*+ Communicator                  +*/
const char * const          teststr)              /*+ Name of test                  +*/
{
  SCOTCH_Arch         archdat;
  SCOTCH_ArchDom      domndat;
  SCOTCH_ArchDom      dfrstdat;
  int                 reduloctab[2];
  int                 reduglbtab[2];
  int                 erronbr;
  int                 o;

  if (expeval != 0)                               /* Do not print expected errors */
    testErrorCaptureStart ();
  SCOTCH_archInit (&archdat);
  o = SCOTCH_archLoadMpi (&archdat, stream, proccomm);
  erronbr = (expeval != 0) ? testErrorCaptureStop () : 1; /* Errors not captured are printed anyway */

  reduloctab[0] = (o == 0) ? 0 : 1;               /* Count failing processes         */
  reduloctab[1] = ((o != 0) && (erronbr == 0)) ? 1 : 0; /* Failures must be reported */
  if (o == 0) {                                   /* If architecture loaded          */
    SCOTCH_archDomFrst (&archdat, &domndat);
    SCOTCH_archDomFrst ((SCOTCH_Arch *) archref, &dfrstdat);
    if ((strcmp (SCOTCH_archName (&archdat), SCOTCH_archName (archref)) != 0) ||
        (SCOTCH_archSize (&archdat) != SCOTCH_archSize ((SCOTCH_Arch *) archref)) ||
        (SCOTCH_archDomSize (&archdat, &domndat) != SCOTCH_archDomSize ((SCOTCH_Arch *) archref, &dfrstdat)) ||
        (SCOTCH_archDomWght (&archdat, &domndat) != SCOTCH_archDomWght ((SCOTCH_Arch *) archref, &dfrstdat)))
      reduloctab[1] = 1;
  }
  SCOTCH_archExit (&archdat);

  if (MPI_Allreduce (reduloctab, reduglbtab, 2, MPI_INT, MPI_SUM, proccomm) != MPI_SUCCESS) {
    SCOTCH_errorPrint ("main: communication error (%s)", teststr);
    return (1);
  }
  if (reduglbtab[1] != 0) {
    SCOTCH_errorPrint ("main: architecture differs from reference, or failure not reported (%s)", teststr);
    return (1);
  }
  if (expeval == 0) {                             /* If success expected */
    if (reduglbtab[0] != 0) {
      SCOTCH_errorPrint ("main: unexpected failure (%s)", teststr);
      return (1);
    }
  }
  else {                                          /* If failure expected, it must be on all processes */
    int                 procglbnbr;

    MPI_Comm_size (proccomm, &procglbnbr);
    if (reduglbtab[0] != procglbnbr) {
      testErrorCapturePrint ();                   /* Show the errors of the failing processes */
      SCOTCH_errorPrint ("main: failure expected on all processes (%s)", teststr);
      return (1);
    }
  }

  return (0);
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
  MPI_Comm            proccomm;
  int                 procglbnbr;                 /* Number of processes                    */
  int                 proclocnum;                 /* Number of this process                 */
  int                 procnum;
  SCOTCH_Arch         arefdat;                    /* Reference architecture, loaded locally */
  FILE *              fileptr;
#ifdef SCOTCH_PTHREAD
  int                 thrdreqlvl;
  int                 thrdprolvl;
#endif /* SCOTCH_PTHREAD */
  int                 o;

  SCOTCH_errorProg (argv[0]);

#ifdef SCOTCH_PTHREAD
  thrdreqlvl = MPI_THREAD_MULTIPLE;
  if (MPI_Init_thread (&argc, &argv, thrdreqlvl, &thrdprolvl) != MPI_SUCCESS) {
    SCOTCH_errorPrint ("main: Cannot initialize (1)");
    exit (EXIT_FAILURE);
  }
#else /* SCOTCH_PTHREAD */
  if (MPI_Init (&argc, &argv) != MPI_SUCCESS) {
    SCOTCH_errorPrint ("main: Cannot initialize (2)");
    exit (EXIT_FAILURE);
  }
#endif /* SCOTCH_PTHREAD */

  if (argc != 3) {
    SCOTCH_errorPrint ("usage: %s target_file other_target_file", argv[0]);
    exit (EXIT_FAILURE);
  }

  proccomm = MPI_COMM_WORLD;
  MPI_Comm_size (proccomm, &procglbnbr);          /* Get communicator data */
  MPI_Comm_rank (proccomm, &proclocnum);

  SCOTCH_archInit (&arefdat);                     /* Load reference architecture locally */
  if ((fileptr = fopen (argv[1], "r")) == NULL) {
    SCOTCH_errorPrint ("main: cannot open target file (1)");
    exit (EXIT_FAILURE);
  }
  if (SCOTCH_archLoad (&arefdat, fileptr) != 0) {
    SCOTCH_errorPrint ("main: cannot load reference architecture");
    exit (EXIT_FAILURE);
  }
  fclose (fileptr);

  o = 0;
  for (procnum = 0; procnum < procglbnbr; procnum ++) { /* Centralized load from every process */
    fileptr = NULL;
    if ((proclocnum == procnum) &&
        ((fileptr = fopen (argv[1], "r")) == NULL)) {
      SCOTCH_errorPrint ("main: cannot open target file (2)");
      exit (EXIT_FAILURE);
    }
    o |= testLoad (fileptr, 0, &arefdat, proccomm, "centralized");
    if (fileptr != NULL)
      fclose (fileptr);
  }

  if ((fileptr = fopen (argv[1], "r")) == NULL) { /* Multiple instances of the same file */
    SCOTCH_errorPrint ("main: cannot open target file (3)");
    exit (EXIT_FAILURE);
  }
  o |= testLoad (fileptr, 0, &arefdat, proccomm, "multiple");
  fclose (fileptr);

  if (procglbnbr > 1) {                           /* Inconsistent architectures must be detected */
    if ((fileptr = fopen (argv[(proclocnum == (procglbnbr - 1)) ? 2 : 1], "r")) == NULL) {
      SCOTCH_errorPrint ("main: cannot open target file (4)");
      exit (EXIT_FAILURE);
    }
    o |= testLoad (fileptr, 1, &arefdat, proccomm, "inconsistent");
    fclose (fileptr);
  }

  o |= testLoad (NULL, 1, &arefdat, proccomm, "no stream");

  if (procglbnbr > 2) {                           /* Neither one nor all streams */
    fileptr = NULL;
    if ((proclocnum < 2) &&
        ((fileptr = fopen (argv[1], "r")) == NULL)) {
      SCOTCH_errorPrint ("main: cannot open target file (5)");
      exit (EXIT_FAILURE);
    }
    o |= testLoad (fileptr, 1, &arefdat, proccomm, "two streams");
    if (fileptr != NULL)
      fclose (fileptr);
  }

  SCOTCH_archExit (&arefdat);

  MPI_Finalize ();

  exit ((o == 0) ? EXIT_SUCCESS : EXIT_FAILURE);
}
