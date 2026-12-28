/* Copyright 2008-2012,2018,2019,2023,2024,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : library_dgraph_map.c                    **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**              : Xavier MULLER                           **/
/**                                                        **/
/**   FUNCTION   : This module is the API for the distri-  **/
/**                buted graph mapping routines of the     **/
/**                libSCOTCH library.                      **/
/**                                                        **/
/**   DATES      : # Version 5.1  : from : 12 jun 2008     **/
/**                                 to   : 31 aug 2011     **/
/**                # Version 6.0  : from : 14 nov 2012     **/
/**                                 to   : 25 apr 2018     **/
/**                # Version 7.0  : from : 27 aug 2019     **/
/**                                 to   : 14 dec 2026     **/
/**                # Version 7.1  : from : 09 mar 2026     **/
/**                                 to   : 28 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include "module.h"
#include "common.h"
#include "context.h"
#include "parser.h"
#include "dgraph.h"
#include "arch.h"
#include "dmapping.h"
#include "kdgraph.h"
#include "kdgraph_map_st.h"
#include "library_dmapping.h"
#include "ptscotch.h"

/************************************/
/*                                  */
/* These routines are the C API for */
/* the parallel mapping routines.   */
/*                                  */
/************************************/

/* This routine initializes an API opaque
** mapping with respect to the given source
** graph and the locations of output parameters.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
SCOTCH_dgraphMapInit (
const SCOTCH_Dgraph * const libgrafptr,           /*+ Graph to map                    +*/
SCOTCH_Dmapping * const     libmappptr,           /*+ Mapping structure to initialize +*/
const SCOTCH_Arch * const   archptr,              /*+ Target architecture used to map +*/
SCOTCH_Num * const          termloctab)           /*+ Mapping array                   +*/
{
  if (sizeof (SCOTCH_Dmapping) < sizeof (LibDmapping)) {
    errorPrint (STRINGIFY (SCOTCH_dgraphMapInit) ": internal error");
    return (1);
  }

  Dgraph * restrict const       grafptr = (Dgraph *) CONTEXTOBJECT (libgrafptr);
  LibDmapping * restrict const  mappptr = (LibDmapping *) libmappptr;

  mappptr->termloctab = ((termloctab == NULL) ||
                         ((void *) termloctab == (void *) grafptr) ||
                         ((void *) termloctab == (void *) libgrafptr)) ? NULL : termloctab;
  return (dmapInit (&mappptr->m, (Arch *) archptr));
}

/* This routine frees an API mapping.
** It returns:
** - void  : in all cases.
*/

void
SCOTCH_dgraphMapExit (
const SCOTCH_Dgraph * const grafptr,
SCOTCH_Dmapping * const     mappptr)
{
  dmapExit (&((LibDmapping *) mappptr)->m);
}

/* This routine attaches a user-provided mapping
** to the given opaque mapping.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
SCOTCH_dgraphMapBuild (
const SCOTCH_Dgraph * const libgrafptr,           /*+ Graph with user mapping    +*/
SCOTCH_Dmapping * const     libmappptr,           /*+ Mapping structure to build +*/
SCOTCH_Num * const          termloctab)           /*+ User mapping array         +*/
{
  Gnum                domnnbr;
  Anum                domnnum;
  ArchDom *           domnloctab;
  DmappingFrag *      fraglocptr;
  Anum *              partloctab;
  Gnum                vertlocadj;
  Gnum                vertlocnum;
  Gnum *              vnumloctab;
  ArchDom             domorgdat;
  int                 cheklocval;
  int                 chekglbval;

  Dgraph * restrict const       grafptr    = (Dgraph *) CONTEXTOBJECT (libgrafptr);
  LibDmapping * restrict const  mappptr    = (LibDmapping *) libmappptr;
  Arch * restrict const         archptr    = (Arch *) &mappptr->m.archdat;
  const Gnum                    vertlocnbr = grafptr->vertlocnbr;

  archDomFrst ((Arch *) archptr, &domorgdat);
  domnnbr = archDomSize ((Arch *) archptr, &domorgdat);

  if (termloctab == NULL) {
    errorPrint (STRINGIFY (SCOTCH_dgraphMapBuild) ": invalid parameters (1)");
    return (1);
  }
#ifdef SCOTCH_DEBUG_DGRAPH1
  for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++) {
    if ((termloctab[vertlocnum] < 0) || (termloctab[vertlocnum] >= domnnbr)) {
      errorPrint (STRINGIFY (SCOTCH_dgraphMapBuild) ": invalid parameters (2)");
      return (1);
    }
  }
#endif /* SCOTCH_DEBUG_DGRAPH1 */

  cheklocval = 0;
  fraglocptr = NULL;
  domnloctab = NULL;
  partloctab = NULL;
  if (((fraglocptr = memAlloc (sizeof (DmappingFrag)))         == NULL) ||
      ((domnloctab = memAlloc (sizeof (ArchDom) * domnnbr))    == NULL) ||
      ((partloctab = memAlloc (sizeof (Anum)    * vertlocnbr)) == NULL) || /* Has to be cloned because will be freed by Scotch */
      ((vnumloctab = memAlloc (sizeof (Gnum)    * vertlocnbr)) == NULL)) {
    if (partloctab != NULL)
      memFree (partloctab);
    if (domnloctab != NULL)
      memFree (domnloctab);
    if (fraglocptr != NULL)
      memFree (fraglocptr);

    cheklocval = 1;
  }
  if (MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, grafptr->proccomm) != MPI_SUCCESS) {
    errorPrint (STRINGIFY (SCOTCH_dgraphMapBuild) ": communication error");
    return (1);
  }
  if (chekglbval != 0) {                          /* If some process could not allocate its arrays */
    if (cheklocval != 0)
      errorPrint (STRINGIFY (SCOTCH_dgraphMapBuild) ": out of memory");
    else {
      memFree (vnumloctab);
      memFree (partloctab);
      memFree (domnloctab);
      memFree (fraglocptr);
    }
    return (1);
  }

  for (vertlocnum = 0, vertlocadj = grafptr->procvrttab[grafptr->proclocnum];
       vertlocnum < vertlocnbr; vertlocnum ++) {
    partloctab[vertlocnum] = (Anum) termloctab[vertlocnum]; /* Clone mapping fragment array, as Anum's */
    vnumloctab[vertlocnum] = vertlocadj + vertlocnum;
  }

  for (domnnum = 0; domnnum < domnnbr; domnnum ++) /* Domain array is indexed by terminal number */
    archDomTerm (archptr, &domnloctab[domnnum], domnnum);

  fraglocptr->vnumtab = vnumloctab;
  fraglocptr->parttab = partloctab;
  fraglocptr->domntab = domnloctab;
  fraglocptr->nextptr = NULL;
  fraglocptr->vertnbr = vertlocnbr;
  fraglocptr->domnnbr = domnnbr;

  mappptr->m.fragptr    = fraglocptr;
  mappptr->m.vertlocmax =
  mappptr->m.vertlocnbr = vertlocnbr;
  mappptr->m.fragnbr    = 1;

  return (0);
}

/* This routine saves the contents of
** the given mapping to the given stream.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
SCOTCH_dgraphMapSave (
const SCOTCH_Dgraph * const   libgrafptr,         /*+ Graph to map    +*/
const SCOTCH_Dmapping * const libmappptr,         /*+ Mapping to save +*/
FILE * const                  stream)             /*+ Output stream   +*/
{
  return (dmapSave (&((LibDmapping *) libmappptr)->m, (Dgraph *) CONTEXTOBJECT (libgrafptr), stream));
}

/* This routine computes a mapping
** of the API mapping structure with
** respect to the given strategy.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
SCOTCH_dgraphMapCompute (
SCOTCH_Dgraph * const       libgrafptr,           /*+ Graph to map       +*/
SCOTCH_Dmapping * const     libmappptr,           /*+ Mapping to compute +*/
SCOTCH_Strat * const        straptr)              /*+ Mapping strategy   +*/
{
  Kdgraph                 mapgrafdat;             /* Effective mapping graph     */
  Kdmapping               mapmappdat;             /* Initial mapping domain      */
  const Strat *           mapstraptr;             /* Pointer to mapping strategy */
  LibDmapping * restrict  srcmappptr;
  Dgraph *                srcgrafptr;
  CONTEXTDECL            (libgrafptr);
  int                     o;

  o = 1;                                          /* Assume an error */

  if (CONTEXTINIT (libgrafptr)) {
    errorPrint (STRINGIFY (SCOTCH_dgraphMapCompute) ": cannot initialize context");
    return (o);
  }

  srcgrafptr = (Dgraph *) CONTEXTGETOBJECT (libgrafptr);
  srcmappptr = (LibDmapping *) libmappptr;

#ifdef SCOTCH_DEBUG_DGRAPH2
  if (dgraphCheck (srcgrafptr) != 0) {
    errorPrint (STRINGIFY (SCOTCH_dgraphMapCompute) ": invalid input graph");
    goto fail;
  }
#endif /* SCOTCH_DEBUG_DGRAPH2 */

  if (*((Strat **) straptr) == NULL) {            /* Set default mapping strategy if necessary */
    ArchDom             archdomnorg;

    archDomFrst (&srcmappptr->m.archdat, &archdomnorg);
    if (archVar (&srcmappptr->m.archdat)) {
      if (SCOTCH_stratDgraphClusterBuild (straptr, 0, srcgrafptr->procglbnbr, 1, 1.0, 0.05))
        goto fail;
    }
    else {
      if (SCOTCH_stratDgraphMapBuild (straptr, 0, srcgrafptr->procglbnbr, archDomSize (&srcmappptr->m.archdat, &archdomnorg), 0.05))
        goto fail;
    }
  }

  mapstraptr = *((Strat **) straptr);
  if (mapstraptr->tablptr != &kdgraphmapststratab) {
    errorPrint (STRINGIFY (SCOTCH_dgraphMapCompute) ": not a parallel graph mapping strategy");
    goto fail;
  }

  if (kdgraphInit (&mapgrafdat, srcgrafptr, &srcmappptr->m) != 0)
    goto fail;
  mapgrafdat.contptr = CONTEXTGETDATA (libgrafptr);
  mapmappdat.mappptr = &srcmappptr->m;

  if (((o = kdgraphMapSt (&mapgrafdat, &mapmappdat, mapstraptr)) == 0) && /* Perform mapping */
      (srcmappptr->termloctab != NULL))
    o = dmapTerm (&srcmappptr->m, &mapgrafdat.s, srcmappptr->termloctab); /* Use "&mapgrafdat.s" to take advantage of ghost arrays */
  kdgraphExit (&mapgrafdat);

fail:
  CONTEXTEXIT (libgrafptr);
  return (o);
}

/* This routine computes a mapping of the
** given graph structure onto the given
** target architecture with respect to the
** given strategy.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
SCOTCH_dgraphMap (
SCOTCH_Dgraph * const       grafptr,              /*+ Graph to map        +*/
const SCOTCH_Arch * const   archptr,              /*+ Target architecture +*/
SCOTCH_Strat * const        straptr,              /*+ Mapping strategy    +*/
SCOTCH_Num * const          termloctab)           /*+ Mapping array       +*/
{
  SCOTCH_Dmapping     mappdat;
  int                 o;

  SCOTCH_dgraphMapInit (grafptr, &mappdat, archptr, termloctab);
  o = SCOTCH_dgraphMapCompute (grafptr, &mappdat, straptr);
  SCOTCH_dgraphMapExit (grafptr, &mappdat);

  return (o);
}

/* This routine computes a partition of
** the given graph structure with respect
** to the given strategy.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
SCOTCH_dgraphPart (
SCOTCH_Dgraph * const       grafptr,              /*+ Graph to map     +*/
const SCOTCH_Num            partnbr,              /*+ Number of parts  +*/
SCOTCH_Strat * const        straptr,              /*+ Mapping strategy +*/
SCOTCH_Num * const          termloctab)           /*+ Mapping array    +*/
{
  SCOTCH_Arch         archdat;
  int                 o;

  SCOTCH_archInit  (&archdat);
  SCOTCH_archCmplt (&archdat, partnbr);
  o = SCOTCH_dgraphMap (grafptr, &archdat, straptr, termloctab);
  SCOTCH_archExit (&archdat);

  return (o);
}

/* This routine parses the given
** mapping strategy.
** It returns:
** - 0   : if string successfully scanned.
** - !0  : on error.
*/

int
SCOTCH_stratDgraphMap (
SCOTCH_Strat * const        straptr,
const char * const          string)
{
  if (*((Strat **) straptr) != NULL)
    stratExit (*((Strat **) straptr));

  if ((*((Strat **) straptr) = stratInit (&kdgraphmapststratab, string)) == NULL) {
    errorPrint (STRINGIFY (SCOTCH_stratDgraphMap) ": error in parallel mapping strategy");
    return (1);
  }

  return (0);
}

/* This routine provides predefined
** mapping strategies.
** It returns:
** - 0   : if string successfully initialized.
** - !0  : on error.
*/

int
SCOTCH_stratDgraphMapBuild (
SCOTCH_Strat * const        straptr,              /*+ Strategy to create              +*/
const SCOTCH_Num            flagval,              /*+ Desired characteristics         +*/
const SCOTCH_Num            procnbr,              /*+ Number of processes for running +*/
const SCOTCH_Num            partnbr,              /*+ Number of expected parts        +*/
const double                kbalval)              /*+ Desired imbalance ratio         +*/
{
  char                bufftab[8192];              /* Should be enough */
  char                bbaltab[32];
  char                kbaltab[32];
  char                verttab[32];
  Gnum                vertnbr;
  char *              difpptr;
  char *              difsptr;
  char *              exapptr;
  char *              exasptr;
  char *              muceptr;

  if ((kbalval < 0.0) || (kbalval > 1.0))
    errorPrintW (STRINGIFY (SCOTCH_stratDgraphMapBuild) ": argument out range");

  sprintf (kbaltab, "%lf", MIN (MAX (kbalval, 0), 1));
  sprintf (bbaltab, "%lf", MIN (MAX (kbalval, 0), 1));

  vertnbr = MAX (2000 * procnbr, 10000);
  vertnbr = MIN (vertnbr, 100000);
  sprintf (verttab, GNUMSTRING, vertnbr);

  strcpy (bufftab, "r{bal=<KBAL>,sep=m{vert=<VERT>,asc=b{bnd=<DIFP><MUCE><EXAP>,org=<MUCE><EXAP>},low=q{strat=(<BIPA>m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}})<EXAS>},seq=q{strat=(<BIPA>m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}})<EXAS>}},seq=r{bal=<KBAL>,poli=S,sep=(<BIPA>m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}})<EXAS>}}");
  stringSubst (bufftab, "<BIPA>", ((flagval & SCOTCH_STRATSPEED) != 0) ? ""
               : "m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}}|");

  muceptr = "/(edge<10000000)?q{strat=f};";       /* Multi-centralization */

  if ((flagval & SCOTCH_STRATBALANCE) != 0) {
    exapptr = "/(levl=0)?x{bal=0};";
    exasptr = "f{bal=0}";
  }
  else {
    exapptr = "/(levl=0)?x{bal=<KBAL>};";         /* Parallel exactifier */
    exasptr = "";
  }

  if ((flagval & SCOTCH_STRATSAFETY) != 0) {
    difpptr = "";
    difsptr = "";
  }
  else {
    difpptr = "(d{pass=40}|)";
    difsptr = "(d{pass=40}|)";
  }

  stringSubst (bufftab, "<MUCE>", muceptr);
  stringSubst (bufftab, "<EXAP>", exapptr);
  stringSubst (bufftab, "<EXAS>", exasptr);
  stringSubst (bufftab, "<DIFP>", difpptr);
  stringSubst (bufftab, "<DIFS>", difsptr);
  stringSubst (bufftab, "<BBAL>", bbaltab);
  stringSubst (bufftab, "<KBAL>", kbaltab);
  stringSubst (bufftab, "<VERT>", verttab);

  if ((flagval & SCOTCH_STRATCONNECTED) != 0)     /* If connected parts wanted, reconnect them at the very end */
    strcat (bufftab, "n");

  return (SCOTCH_stratDgraphMap (straptr, bufftab));
}

/* This routine provides predefined
** clustering strategies.
** It returns:
** - 0   : if string successfully initialized.
** - !0  : on error.
*/

int
SCOTCH_stratDgraphClusterBuild (
SCOTCH_Strat * const        straptr,              /*+ Strategy to create              +*/
const SCOTCH_Num            flagval,              /*+ Desired characteristics         +*/
const SCOTCH_Num            procnbr,              /*+ Number of processes for running +*/
const SCOTCH_Num            pwgtval,              /*+ Threshold part load             +*/
const double                densval,              /*+ Threshold density value         +*/
const double                bbalval)              /*+ Maximum imbalance ratio         +*/
{
  char                bufftab[8192];              /* Should be enough */
  char                bbaltab[32];
  char                denstab[32];
  char                pwgttab[32];
  char                verttab[32];
  Gnum                vertnbr;
  char *              difpptr;
  char *              difsptr;
  char *              exapptr;
  char *              exasptr;
  char *              muceptr;

  if ((densval < 0.0) || (densval > 1.0))
    errorPrintW (STRINGIFY (SCOTCH_stratDgraphClusterBuild) ": argument out range (1)");
  if ((bbalval < 0.0) || (bbalval > 1.0))
    errorPrintW (STRINGIFY (SCOTCH_stratDgraphClusterBuild) ": argument out range (2)");

  sprintf (bbaltab, "%lf", MIN (MAX (bbalval, 0), 1));
  sprintf (denstab, "%lf", MIN (MAX (densval, 0), 1));
  sprintf (pwgttab, GNUMSTRING, pwgtval);

  vertnbr = MAX (2000 * procnbr, 10000);
  vertnbr = MIN (vertnbr, 100000);
  sprintf (verttab, GNUMSTRING, vertnbr);

  strcpy (bufftab, "r{sep=/((load><PWGT>)&!(edge>vert*<DENS>*(vert-1)))?m{vert=<VERT>,asc=b{bnd=<DIFP><MUCE><EXAP>,org=<MUCE><EXAP>},low=q{strat=(<BIPA>m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}})<EXAS>},seq=q{strat=/((load><PWGT>)&!(edge>vert*<DENS>*(vert-1)))?(<BIPA>m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}})<EXAS>;}};,seq=r{sep=/((load><PWGT>)&!(edge>vert*<DENS>*(vert-1)))?(<BIPA>m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}})<EXAS>;}}");
  stringSubst (bufftab, "<BIPA>", ((flagval & SCOTCH_STRATSPEED) != 0) ? ""
               : "m{vert=80,low=h{pass=10}f{bal=<BBAL>,move=80},asc=b{bnd=<DIFS>f{bal=<BBAL>,move=80},org=f{bal=<BBAL>,move=80}}}|");

  muceptr = "/(edge<10000000)?q{strat=f};";       /* Multi-centralization */

  if ((flagval & SCOTCH_STRATBALANCE) != 0) {
    exapptr = "x{bal=0}";
    exasptr = "f{bal=0}";
  }
  else {
    exapptr = "x{bal=<BBAL>}";                    /* Parallel exactifier  */
    exasptr = "";
  }

  if ((flagval & SCOTCH_STRATSAFETY) != 0) {
    difpptr = "";
    difsptr = "";
  }
  else {
    difpptr = "(d{pass=40}|)";
    difsptr = "(d{pass=40}|)";
  }

  stringSubst (bufftab, "<MUCE>", muceptr);
  stringSubst (bufftab, "<EXAP>", exapptr);
  stringSubst (bufftab, "<EXAS>", exasptr);
  stringSubst (bufftab, "<DIFP>", difpptr);
  stringSubst (bufftab, "<DIFS>", difsptr);
  stringSubst (bufftab, "<BBAL>", bbaltab);
  stringSubst (bufftab, "<DENS>", denstab);
  stringSubst (bufftab, "<PWGT>", pwgttab);
  stringSubst (bufftab, "<VERT>", verttab);

  if ((flagval & SCOTCH_STRATCONNECTED) != 0)     /* If connected clusters wanted, reconnect them at the very end */
    strcat (bufftab, "n");

  return (SCOTCH_stratDgraphMap (straptr, bufftab));
}
