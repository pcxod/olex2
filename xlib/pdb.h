/******************************************************************************
* Copyright (c) 2004-2011 O. Dolomanov, OlexSys                               *
*                                                                             *
* This file is part of the OlexSys Development Framework.                     *
*                                                                             *
* This source file is distributed under the terms of the licence located in   *
* the root folder.                                                            *
******************************************************************************/

#ifndef __olx_xl_pdb_H
#define __olx_xl_pdb_H
#include "xfiles.h"
BeginXlibNamespace()

class TPdb: public TBasicCFile  {
private:
  void Clear();
protected:
public:
  TPdb()  {}
  virtual ~TPdb()  {  Clear();  }
  virtual void SaveToStrings(TStrList& Strings);
  virtual void LoadFromStrings(const TStrList& Strings);
  virtual bool Adopt(TXFile &, int);
  virtual IOlxObject* Replicate() const {  return new TPdb;  }
  /* EM, NMR and model entries carry the placeholder cell of the PDB format,
  a=b=c=1 A, 90/90/90, P 1: there is no lattice. Fractionalised with it the
  coordinates stay angstroems, beyond what a symmetry operation id can hold
  (see TXFile::PostLoad). Shared by this reader and the mmCIF one in TCif.
  */
  static bool IsPlaceholderCell(const TAsymmUnit& au);
  // free space around the atoms, so no image comes within this of another
  static const double PlaceholderBoxMargin;
  /* the atoms' ccrd() must hold the deposited cartesian coordinates: sets an
  orthogonal P1 box that encloses them with PlaceholderBoxMargin to spare along
  each axis and fractionalises them with it. Nothing is shifted, so the
  cartesian frame stays the deposited one.
  */
  static void ReplacePlaceholderCell(TAsymmUnit& au, const olxstr& method);
};

EndXlibNamespace()
#endif
