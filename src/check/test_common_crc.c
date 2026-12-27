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
/**   NAME       : test_common_crc.c                       **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the CRC computation   **/
/**                routine of the libScotch library.       **/
/**                                                        **/
/**   DATES      : # Version 7.0  : from : 27 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#define C_DATASIZ                   1000          /* Size of test data */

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
  const char *        strgptr = "123456789";      /* Standard check string     */
  byte                datatab[C_DATASIZ];         /* Test data                 */
  UINT32              crcval;
  size_t              datanum;

  errorProg (argv[0]);

  if (argc != 1) {
    errorPrint ("usage: %s", argv[0]);
    exit (EXIT_FAILURE);
  }

  if ((crcval = memCrc (strgptr, 9, 0)) != ((UINT32) 0xCBF43926)) { /* Standard check value of CRC-32 */
    errorPrint ("main: invalid CRC of check string");
    exit (EXIT_FAILURE);
  }
  if (memCrc (datatab, 0, crcval) != crcval) {    /* Empty area does not change CRC */
    errorPrint ("main: invalid CRC of empty area");
    exit (EXIT_FAILURE);
  }

  for (datanum = 0; datanum < C_DATASIZ; datanum ++)
    datatab[datanum] = (byte) (datanum * 7 + 3);
  crcval = memCrc (datatab, C_DATASIZ, 0);
  for (datanum = 0; datanum <= C_DATASIZ; datanum += 37) { /* CRC of whole area equals CRC of its chained parts */
    if (memCrc (datatab + datanum, C_DATASIZ - datanum, memCrc (datatab, datanum, 0)) != crcval) {
      errorPrint ("main: invalid chained CRC");
      exit       (EXIT_FAILURE);
    }
  }

  exit (EXIT_SUCCESS);
}
