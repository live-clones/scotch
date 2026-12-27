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
/**   NAME       : test_scotch_error_capture.c             **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module provides local versions of  **/
/**                the error routines, which are chosen    **/
/**                by the linker over those of the error   **/
/**                library, so that the errors that a      **/
/**                test expects can be captured instead    **/
/**                of being printed in the test log.       **/
/**                                                        **/
/**   DATES      : # Version 7.0  : from : 27 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This file is meant to be included by  **/
/**                  the test programs that need it, after **/
/**                  "module.h" and "common.h", so that    **/
/**                  the routines below get the same       **/
/**                  renamed symbols as the ones of the    **/
/**                  error library. All three of them      **/
/**                  must be defined, so that the error    **/
/**                  library module is never linked in.    **/
/**                # When TEST_ERROR_CAPTURE_MPI is        **/
/**                  defined, as done by                   **/
/**                  "test_ptscotch_error_capture.c", the  **/
/**                  messages are prefixed by the rank of  **/
/**                  the process, as done by the error     **/
/**                  library of PT-Scotch.                 **/
/**                                                        **/
/************************************************************/

/*
**  The defines.
*/

#define TEST_ERROR_CAPTURE_BUFFSIZ  4096          /*+ Size of buffer of captured messages +*/

/*
**  The static variables.
*/

static char                 C_erroProgName[32] = ""; /*+ Program name for error messages      +*/
static int                  C_erroCaptFlag     = 0; /*+ Set if errors are to be captured      +*/
static int                  C_erroCaptNbr      = 0; /*+ Number of errors captured             +*/
static size_t               C_erroCaptSiz      = 0; /*+ Number of characters in buffer        +*/
static char                 C_erroCaptBuff[TEST_ERROR_CAPTURE_BUFFSIZ]; /*+ Captured messages +*/

/**************************************/
/*                                    */
/* The local versions of the error    */
/* routines, and the capture routines */
/*                                    */
/**************************************/

/* This routine records the program name
** for error reporting.
** It returns:
** - void  : in all cases.
*/

void
errorProg (
const char * const          progstr)              /*+ Program name +*/
{
  strncpy (C_erroProgName, progstr, 31);
  C_erroProgName[31] = '\0';
}

/* This routine formats a message, with a
** header given by its level, into the given
** buffer.
** It returns:
** - void  : in all cases.
*/

static
void
errorPrintFormat (
char * const                buffptr,              /*+ Buffer to write to +*/
const size_t                buffsiz,              /*+ Size of buffer     +*/
const char * const          levlstr,              /*+ Message level      +*/
const char * const          errstr,               /*+ printf-like format +*/
va_list                     errlist)              /*+ Argument list      +*/
{
  int                 charnbr;
#ifdef TEST_ERROR_CAPTURE_MPI
  int                 proclocnum;

  if ((MPI_Initialized (&proclocnum) == MPI_SUCCESS) &&
      (proclocnum != 0)                              &&
      (MPI_Comm_rank (MPI_COMM_WORLD, &proclocnum) == MPI_SUCCESS))
    charnbr = snprintf (buffptr, buffsiz, "%s(%d): %s: ", C_erroProgName, proclocnum, levlstr);
  else
#endif /* TEST_ERROR_CAPTURE_MPI */
  charnbr = snprintf (buffptr, buffsiz, "%s: %s: ", C_erroProgName, levlstr);
  if ((charnbr >= 0) && ((size_t) charnbr < buffsiz))
    vsnprintf (buffptr + charnbr, buffsiz - charnbr, errstr, errlist);
}

/* This routine prints an error message or,
** while errors are captured, appends it to
** the buffer of captured messages.
** It returns:
** - void  : in all cases.
*/

void
errorPrint (
const char * const          errstr,               /*+ printf-like variable argument list */
...)
{
  char                linetab[512];
  va_list             errlist;

  va_start         (errlist, errstr);
  errorPrintFormat (linetab, sizeof (linetab), "ERROR", errstr, errlist);
  va_end           (errlist);

  if (C_erroCaptFlag != 0) {                      /* If errors are captured */
    int                 charnbr;

    C_erroCaptNbr ++;
    charnbr = snprintf (C_erroCaptBuff + C_erroCaptSiz, TEST_ERROR_CAPTURE_BUFFSIZ - C_erroCaptSiz, "%s\n", linetab);
    if (charnbr > 0)                              /* Buffer is truncated if too small */
      C_erroCaptSiz = MIN (C_erroCaptSiz + charnbr, TEST_ERROR_CAPTURE_BUFFSIZ - 1);
    return;
  }

  fprintf (stderr, "%s\n", linetab);
  fflush  (stderr);
}

/* This routine prints a warning message.
** Warnings are never captured.
** It returns:
** - void  : in all cases.
*/

void
errorPrintW (
const char * const          errstr,               /*+ printf-like variable argument list */
...)
{
  char                linetab[512];
  va_list             errlist;

  va_start         (errlist, errstr);
  errorPrintFormat (linetab, sizeof (linetab), "WARNING", errstr, errlist);
  va_end           (errlist);

  fprintf (stderr, "%s\n", linetab);
  fflush  (stderr);
}

/* This routine starts capturing error
** messages, and empties the buffer of
** captured messages.
** It returns:
** - void  : in all cases.
*/

static
void
testErrorCaptureStart (void)
{
  C_erroCaptFlag    = 1;
  C_erroCaptNbr     = 0;
  C_erroCaptSiz     = 0;
  C_erroCaptBuff[0] = '\0';
}

/* This routine stops capturing error
** messages. The captured messages are
** kept, so that they can be printed if
** the failure was not the expected one.
** It returns:
** - n  : the number of errors captured.
*/

static
int
testErrorCaptureStop (void)
{
  C_erroCaptFlag = 0;
  return (C_erroCaptNbr);
}

/* This routine prints the captured error
** messages, e.g. when the failure was not
** the expected one.
** It returns:
** - void  : in all cases.
*/

static
void
testErrorCapturePrint (void)
{
  fputs  (C_erroCaptBuff, stderr);
  fflush (stderr);
}
