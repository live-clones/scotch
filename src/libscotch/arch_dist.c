/* Copyright 2011,2014,2018,2023,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : arch_dist.c                             **/
/**                                                        **/
/**   AUTHOR     : Sebastien FOURESTIER (v6.0)             **/
/**                Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module handles the distance        **/
/**                multiplicator pseudo-architecture       **/
/**                functions.                              **/
/**                                                        **/
/**   DATES      : # Version 6.0  : from : 14 feb 2011     **/
/**                                 to   : 30 jun 2014     **/
/**                # Version 7.0  : from : 18 feb 2018     **/
/**                                 to   : 16 dec 2026     **/
/**                                                        **/
/**   NOTES      : # This pseudo-architecture is used by   **/
/**                  graph repartitioning routines to      **/
/**                  handle floating-point migration       **/
/**                  costs.                                **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include "module.h"
#include "common.h"
#include "arch.h"
#include "arch_dist.h"

/**************************************/
/*                                    */
/* These are the entry points for the */
/* distance graph routines. They are  */
/* used only in debugging mode, to    */
/* provide breakpoints for routines   */
/* which are else implemented as      */
/* macros for the sake of efficiency. */
/*                                    */
/**************************************/

/* This routine loads the distance
** graph architecture.
** It returns:
** - 0   : if the architecture has been successfully read.
** - !0  : on error.
*/

int
archDistArchLoad (
ArchDist * restrict const   archptr,
FILE * restrict const       stream)
{
  Arch *              dstarchptr;

#ifdef SCOTCH_DEBUG_ARCH1
  if (sizeof (ArchDist) > sizeof (ArchDummy)) {
    errorPrint ("archDistArchLoad: invalid type specification");
    return (1);
  }
#endif /* SCOTCH_DEBUG_ARCH1 */

  archptr->archptr = NULL;                        /* Make sure archDistArchFree() will work on error */

  if (intLoad (stream, &archptr->crloval) != 1) {
    errorPrint ("archDistArchLoad: bad input (1)");
    return (1);
  }

  if ((dstarchptr = memAlloc (sizeof (Arch))) == NULL) {
    errorPrint ("archDistArchLoad: out of memory");
    return (1);
  }

  archInit (dstarchptr);                          /* Prepare architecture to be freed in case of error */
  if (archLoad (dstarchptr, stream) != 0) {       /* Load sub-architecture                             */
    errorPrint ("archDistArchLoad: bad input (2)");
    memFree    (dstarchptr);
    return (1);
  }
  archptr->archptr = dstarchptr;

  return (0);
}

/* This routine saves the
** distance graph architecture.
** It returns:
** - 0   : if the architecture has been successfully written.
** - !0  : on error.
*/

int
archDistArchSave (
const ArchDist * const      archptr,
FILE * restrict const       stream)
{
#ifdef SCOTCH_DEBUG_ARCH1
  if (sizeof (ArchDist) > sizeof (ArchDummy)) {
    errorPrint ("archDistArchSave: invalid type specification");
    return (1);
  }
#endif /* SCOTCH_DEBUG_ARCH1 */

  if (fprintf (stream, ANUMSTRING "\t",
               (Anum) archptr->crloval) == EOF) {
    errorPrint ("archDistArchSave: bad output");
    return (1);
  }

  return (archSave (archptr->archptr, stream));   /* Save sub-architecture */
}

/* This routine frees the sub-architecture structures.
** It returns:
** - 0   : if the architecture has been successfully freed.
** - !0  : on error.
*/

int
archDistArchFree (
ArchDist * const            archptr)
{
#ifdef SCOTCH_DEBUG_ARCH1
  if (sizeof (ArchDist) > sizeof (ArchDummy)) {
    errorPrint ("archDistArchFree: invalid type specification");
    return (1);
  }
#endif /* SCOTCH_DEBUG_ARCH1 */

  if ((archArch (archptr)->flagval & ARCHFREE) != 0) { /* If sub-architecture needs to be freed too */
    if (archptr->archptr != NULL) {
      archFree (archptr->archptr);
      memFree  (archptr->archptr);
    }
  }

  return (0);
}

/* This routine builds the distance graph
** architecture of an original architecture.
** It returns:
** - 0   : if the architecture has been successfully built.
** - !0  : on error.
*/

int
archDistArchBuild (
Arch * const                archptr,
Arch * const                orgarchptr,
const Anum                  crloval)
{
  ArchDist *          archdataptr;

  archInit (archptr);                             /* Initialize architecture body */
  archptr->clasptr = archClass ("dist");          /* Set architecture class       */
  archptr->flagval = orgarchptr->flagval;         /* Set architecture flag        */
  archdataptr = (ArchDist *) (void *) &archptr->data;
  archdataptr->archptr = orgarchptr;
  archdataptr->crloval = crloval;

  return (0);
}

/* This routine initializes the matching
** data structure of the sub-architecture.
** It returns:
** - 0   : if the data structure has been
**         successfully initialized.
** - !0  : on error.
*/

int
archDistMatchInit (
ArchDistMatch * restrict const  matcptr,
const ArchDist * restrict const archptr)
{
  if ((archptr->archptr->clasptr->flagval & ARCHVAR) != 0) {
    errorPrint ("archDistMatchInit: variable-sized architectures not supported");
    return (1);
  }
  if (archptr->archptr->clasptr->matchInit == NULL) {
    errorPrint ("archDistMatchInit: sub-architecture not supported");
    return (1);
  }

  if ((matcptr->matcptr = memAlloc (sizeof (ArchMatchDummy))) == NULL) {
    errorPrint ("archDistMatchInit: out of memory");
    return (1);
  }
  matcptr->archptr = archptr->archptr;

  if (archptr->archptr->clasptr->matchInit (matcptr->matcptr, &archptr->archptr->data) != 0) { /* Initialize matching structure of sub-architecture */
    errorPrint ("archDistMatchInit: cannot initialize matching structure");
    memFree    (matcptr->matcptr);
    return (1);
  }

  return (0);
}

/* This routine frees the matching data
** structure.
** It returns:
** - void  : in all cases.
*/

void
archDistMatchExit (
ArchDistMatch * restrict const  matcptr)
{
  matcptr->archptr->clasptr->matchExit (matcptr->matcptr);
  memFree (matcptr->matcptr);
}

/* This routine computes a matching from
** the current state of the matching structure.
** It returns:
** - >=0  : size of matching.
** - <0   : on error.
*/

Anum
archDistMatchMate (
ArchDistMatch * restrict const      matcptr,
ArchCoarsenMulti ** restrict const  multptr)
{
  return (matcptr->archptr->clasptr->matchMate (matcptr->matcptr, multptr));
}

/* This function returns the smallest number
** of terminal domain included in the given
** domain.
*/

ArchDomNum
archDistDomNum (
const ArchDist * const      archptr,
const ArchDom * const       domptr)
{
  return (archDomNum (archptr->archptr, domptr)); /* Call proper routine */
}

/* This function returns the terminal domain associated
** with the given terminal number in the architecture.
** It returns:
** - 0  : if label is valid and domain has been updated.
** - 1  : if label is invalid.
** - 2  : on error.
*/

int
archDistDomTerm (
const ArchDist * const      archptr,
ArchDom * const             domptr,
const ArchDomNum            domnum)
{
  return (archDomTerm (archptr->archptr, domptr, domnum)); /* Call proper routine */
}

/* This function returns the number of
** elements in the distance domain.
*/

Anum
archDistDomSize (
const ArchDist * const      archptr,
const ArchDom * const       domptr)
{
  return (archDomSize (archptr->archptr, domptr)); /* Call proper routine */
}

/* This function returns the weight of
** the given distance domain.
*/

Anum
archDistDomWght (
const ArchDist * const      archptr,
const ArchDom * const       domptr)
{
  return (archDomWght (archptr->archptr, domptr)); /* Call proper routine */
}

/* This function returns the average
** distance between two distance
** subdomains.
*/

Anum
archDistDomDist (
const ArchDist * const      archptr,
const ArchDom * const       dom0ptr,
const ArchDom * const       dom1ptr)
{
  return (archptr->crloval * archDomDist (archptr->archptr, dom0ptr, dom1ptr));
}

/* This function sets the biggest
** domain available for this
** architecture.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
archDistDomFrst (
const ArchDist * const      archptr,
ArchDom * restrict const    domptr)
{
  return (archDomFrst (archptr->archptr, domptr)); /* Call proper routine */
}

/* This routine reads domain information
** from the given stream.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
archDistDomLoad (
const ArchDist * const      archptr,
ArchDom * restrict const    domptr,
FILE * const                stream)
{
  return (archDomLoad (archptr->archptr, domptr, stream)); /* Call proper routine */
}

/* This routine saves domain information
** to the given stream.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
archDistDomSave (
const ArchDist * const      archptr,
const ArchDom * const       domptr,
FILE * const                stream)
{
  return (archDomSave (archptr->archptr, domptr, stream)); /* Call proper routine */
}

/* This function tries to split a distance
** graph domain into two subdomains.
** It returns:
** - 0  : if bipartitioning succeeded.
** - 1  : if bipartitioning could not be performed.
** - 2  : on error.
*/

int
archDistDomBipart (
const ArchDist * const      archptr,
const ArchDom * const       domptr,
ArchDom * restrict const    dom0ptr,
ArchDom * restrict const    dom1ptr)
{
  return (archDomBipart (archptr->archptr, domptr, dom0ptr, dom1ptr)); /* Call proper routine */
}

/* This function checks if dom1 is
** included in dom0.
** It returns:
** - 0  : if dom1 is not included in dom0.
** - 1  : if dom1 is included in dom0.
** - 2  : on error.
*/

int
archDistDomIncl (
const ArchDist * const      archptr,
const ArchDom * const       dom0ptr,
const ArchDom * const       dom1ptr)
{
  return (archDomIncl (archptr->archptr, dom0ptr, dom1ptr)); /* Call proper routine */
}
