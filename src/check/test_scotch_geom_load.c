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
/**   NAME       : test_scotch_geom_load.c                 **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_graphGeomLoadScot () and     **/
/**                SCOTCH_meshGeomLoadScot () routines,    **/
/**                with geometry files that may hold more  **/
/**                coordinates than there are vertices.    **/
/**                                                        **/
/**   DATES      : # Version 7.0  : from : 26 dec 2026     **/
/**                                 to   : 26 dec 2026     **/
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

/*
**  The type and structure definitions.
*/

/*+ The geometry file data. +*/

typedef struct GeomFile_ {
  SCOTCH_Num                dimnnbr;              /*+ Number of dimensions          +*/
  SCOTCH_Num                coornbr;              /*+ Number of coordinate lines    +*/
  SCOTCH_Num *              lbltab;               /*+ Labels of coordinate lines    +*/
  double *                  coortab;              /*+ Coordinates of all lines      +*/
} GeomFile;

/*************************/
/*                       */
/* The utility routines. */
/*                       */
/*************************/

/* This routine reads a geometry file
** on its own, to provide reference data.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
geomFileLoad (
GeomFile * const            fileptr,
const char * const          nameptr)
{
  FILE *              streptr;
  SCOTCH_Num          dimnval;
  SCOTCH_Num          coorval;
  SCOTCH_Num          coornum;

  if ((streptr = fopen (nameptr, "r")) == NULL)
    return (1);
  if ((fscanf (streptr, SCOTCH_NUMSTRING SCOTCH_NUMSTRING, &dimnval, &coorval) != 2) ||
      (dimnval < 1) || (dimnval > 3) || (coorval < 0)) {
    fclose (streptr);
    return (1);
  }
  fileptr->dimnnbr = dimnval;
  fileptr->coornbr = coorval;
  if (((fileptr->lbltab  = malloc ((coorval + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((fileptr->coortab = malloc ((coorval * dimnval + 1) * sizeof (double))) == NULL)) {
    fclose (streptr);
    return (1);
  }
  for (coornum = 0; coornum < fileptr->coornbr; coornum ++) {
    SCOTCH_Num          lblval;
    SCOTCH_Num          dimnnum;

    if (fscanf (streptr, SCOTCH_NUMSTRING, &lblval) != 1) {
      fclose (streptr);
      return (1);
    }
    fileptr->lbltab[coornum] = lblval;
    for (dimnnum = 0; dimnnum < fileptr->dimnnbr; dimnnum ++) {
      if (fscanf (streptr, "%lf", &fileptr->coortab[coornum * fileptr->dimnnbr + dimnnum]) != 1) {
        fclose (streptr);
        return (1);
      }
    }
  }
  fclose (streptr);

  return (0);
}

/* This routine checks that the coordinates
** loaded for a vertex are the ones of the
** line with the same label in the file.
** It returns:
** - 0   : if coordinates match.
** - !0  : on error.
*/

static
int
geomFileCheck (
const GeomFile * const      fileptr,
const SCOTCH_Num            lblval,
const double * const        coorptr)
{
  SCOTCH_Num          coornum;
  SCOTCH_Num          dimnnum;

  for (coornum = 0; coornum < fileptr->coornbr; coornum ++) {
    if (fileptr->lbltab[coornum] == lblval)
      break;
  }
  if (coornum >= fileptr->coornbr)
    return (1);

  for (dimnnum = 0; dimnnum < fileptr->dimnnbr; dimnnum ++) {
    if (coorptr[dimnnum] != fileptr->coortab[coornum * fileptr->dimnnbr + dimnnum])
      return (1);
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
  GeomFile            geofdat;
  SCOTCH_Geom         geomdat;
  SCOTCH_Num          dimnnbr;
  double *            geomtab;
  FILE *              srcfileptr;
  FILE *              geofileptr;
  SCOTCH_Num          vertnum;

  SCOTCH_errorProg (argv[0]);

  if ((argc != 4) ||
      ((argv[1][0] != 'g') && (argv[1][0] != 'm'))) {
    SCOTCH_errorPrint ("usage: %s {g|m} graph_or_mesh_file geometry_file", argv[0]);
    exit (EXIT_FAILURE);
  }

  if (geomFileLoad (&geofdat, argv[3]) != 0) {
    SCOTCH_errorPrint ("main: cannot read reference geometry file");
    exit (EXIT_FAILURE);
  }

  if ((srcfileptr = fopen (argv[2], "r")) == NULL) {
    SCOTCH_errorPrint ("main: cannot open source file");
    exit (EXIT_FAILURE);
  }
  if ((geofileptr = fopen (argv[3], "r")) == NULL) {
    SCOTCH_errorPrint ("main: cannot open geometry file");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_geomInit (&geomdat) != 0) {
    SCOTCH_errorPrint ("main: cannot initialize geometry");
    exit (EXIT_FAILURE);
  }

  if (argv[1][0] == 'g') {                        /* If graph */
    SCOTCH_Graph        grafdat;
    SCOTCH_Num          baseval;
    SCOTCH_Num          vertnbr;
    SCOTCH_Num *        vlbltab;

    if (SCOTCH_graphInit (&grafdat) != 0) {
      SCOTCH_errorPrint ("main: cannot initialize graph");
      exit (EXIT_FAILURE);
    }
    if (SCOTCH_graphGeomLoadScot (&grafdat, &geomdat, srcfileptr, geofileptr, NULL) != 0) { /* Read graph and geometry at once */
      SCOTCH_errorPrint ("main: cannot load graph and geometry");
      exit (EXIT_FAILURE);
    }
    SCOTCH_graphData (&grafdat, &baseval, &vertnbr, NULL, NULL, NULL, &vlbltab, NULL, NULL, NULL);
    SCOTCH_geomData  (&geomdat, &dimnnbr, &geomtab);
    if (dimnnbr != geofdat.dimnnbr) {
      SCOTCH_errorPrint ("main: invalid graph geometry dimension");
      exit (EXIT_FAILURE);
    }
    for (vertnum = 0; vertnum < vertnbr; vertnum ++) {
      if (geomFileCheck (&geofdat, (vlbltab != NULL) ? vlbltab[vertnum] : vertnum, geomtab + vertnum * dimnnbr) != 0) {
        SCOTCH_errorPrint ("main: invalid graph vertex coordinates (" SCOTCH_NUMSTRING ")", vertnum);
        exit (EXIT_FAILURE);
      }
    }
    printf ("Graph: " SCOTCH_NUMSTRING " vertices, " SCOTCH_NUMSTRING " coordinate lines\n", vertnbr, geofdat.coornbr);

    SCOTCH_graphExit (&grafdat);
  }
  else {                                          /* Mesh */
    SCOTCH_Mesh         meshdat;
    SCOTCH_Num          vnodbas;
    SCOTCH_Num          vnodnbr;
    SCOTCH_Num          velmbas;
    SCOTCH_Num *        vlbltab;

    if (SCOTCH_meshInit (&meshdat) != 0) {
      SCOTCH_errorPrint ("main: cannot initialize mesh");
      exit (EXIT_FAILURE);
    }
    if (SCOTCH_meshGeomLoadScot (&meshdat, &geomdat, srcfileptr, geofileptr, NULL) != 0) { /* Read mesh and geometry at once */
      SCOTCH_errorPrint ("main: cannot load mesh and geometry");
      exit (EXIT_FAILURE);
    }
    SCOTCH_meshData (&meshdat, &velmbas, &vnodbas, NULL, &vnodnbr, NULL, NULL, NULL, NULL, &vlbltab, NULL, NULL, NULL);
    SCOTCH_geomData (&geomdat, &dimnnbr, &geomtab);
    if (dimnnbr != geofdat.dimnnbr) {
      SCOTCH_errorPrint ("main: invalid mesh geometry dimension");
      exit (EXIT_FAILURE);
    }
    for (vertnum = 0; vertnum < vnodnbr; vertnum ++) { /* Node labels are node numbers when mesh is not labeled */
      if (geomFileCheck (&geofdat, (vlbltab != NULL) ? vlbltab[vnodbas - ((velmbas < vnodbas) ? velmbas : vnodbas) + vertnum] : (vnodbas + vertnum),
                         geomtab + vertnum * dimnnbr) != 0) {
        SCOTCH_errorPrint ("main: invalid mesh node coordinates (" SCOTCH_NUMSTRING ")", vertnum);
        exit (EXIT_FAILURE);
      }
    }
    printf ("Mesh: " SCOTCH_NUMSTRING " nodes, " SCOTCH_NUMSTRING " coordinate lines\n", vnodnbr, geofdat.coornbr);

    SCOTCH_meshExit (&meshdat);
  }

  fclose (srcfileptr);
  fclose (geofileptr);
  SCOTCH_geomExit (&geomdat);
  free (geofdat.lbltab);
  free (geofdat.coortab);

  exit (EXIT_SUCCESS);
}
