/******************************************************************************
* Copyright (c) 2004-2011 O. Dolomanov, OlexSys                               *
*                                                                             *
* This file is part of the OlexSys Development Framework.                     *
*                                                                             *
* This source file is distributed under the terms of the licence located in   *
* the root folder.                                                            *
******************************************************************************/

#include "hkl.h"

namespace test  {

void reflection_tests(OlxTests& t)  {
  t.description = __OlxSrcInfo;
  TReflection ref(0, 1, 2, 10, 1, 0);
  if( ref.GetBatch() != 0 )
    throw TFunctionFailedException(__OlxSourceInfo, "batch");
  ref.SetBatch(2);
  if( ref.GetBatch() != 2 )
    throw TFunctionFailedException(__OlxSourceInfo, "batch");
  ref.SetBatch(0);
  if( ref.GetBatch() != 0 )
    throw TFunctionFailedException(__OlxSourceInfo, "batch");

  if( ref.GetMultiplicity() != 1 )
    throw TFunctionFailedException(__OlxSourceInfo, "mult");
  ref.IncMultiplicity();
  if( ref.GetMultiplicity() != 2 )
    throw TFunctionFailedException(__OlxSourceInfo, "mult");
  ref.SetMultiplicity(16);
  if( ref.GetMultiplicity() != 16 )
    throw TFunctionFailedException(__OlxSourceInfo, "mult");
  ref.SetMultiplicity(0);
  if( ref.GetMultiplicity() != 0 )
    throw TFunctionFailedException(__OlxSourceInfo, "mult");

  if( ref.IsAbsent() )
    throw TFunctionFailedException(__OlxSourceInfo, "absent");
  ref.SetAbsent(true);
  if( !ref.IsAbsent() )
    throw TFunctionFailedException(__OlxSourceInfo, "absent");

  if( ref.IsCentric() )
    throw TFunctionFailedException(__OlxSourceInfo, "centric");
  ref.SetCentric(true);
  if( !ref.IsCentric() )
    throw TFunctionFailedException(__OlxSourceInfo, "centric");

  if( ref.IsOmitted() )
    throw TFunctionFailedException(__OlxSourceInfo, "omitted");
  ref.SetOmitted(true);
  if( !ref.IsOmitted() )
    throw TFunctionFailedException(__OlxSourceInfo, "omitted");

  if( ref.GetBatch() != 0 )
    throw TFunctionFailedException(__OlxSourceInfo, "batch");
  if( ref.GetMultiplicity() != 0 )
    throw TFunctionFailedException(__OlxSourceInfo, "mult");

  if( olxstr(ref.ToString()) != "   0   1   2   10.00    1.00   0" )
    throw TFunctionFailedException(__OlxSourceInfo, "ToString");
  if( olxstr(ref.ToNString()) != "-1.          0   1   2   10.00    1.00   0" )
    throw TFunctionFailedException(__OlxSourceInfo, "ToString");
  ref.SetOmitted(false);
  if( olxstr(ref.ToNString()) != "+1.          0   1   2   10.00    1.00   0" )
    throw TFunctionFailedException(__OlxSourceInfo, "ToNString");

  if( !ref.FromNString("-1.          0   1   2   10.00    1.00   0") ||
       olxstr(ref.ToNString()) != "-1.          0   1   2   10.00    1.00   0" )
    throw TFunctionFailedException(__OlxSourceInfo, "FromNString");
}

static void check_hkl(const TStrList& lines, size_t count, double I, double s,
  int batch, const char* what)
{
  THklFile hkl;
  hkl.LoadFromStrings(lines, false);
  if (hkl.RefCount() != count || hkl[1].GetH() != 2 || hkl[1].GetI() != I ||
    hkl[1].GetS() != s || hkl[1].GetBatch() != batch)
  {
    throw TFunctionFailedException(__OlxSourceInfo, what);
  }
}

void hkl_format_tests(OlxTests& t) {
  t.description = __OlxSrcInfo;
  const int nb = TReflection::NoBatchSet;
  // LIST 4 as in COD 7221143: the first line has lost its leading spaces
  TStrList l;
  l << " 1   0   0    26985.60    26715.33    407.80 o"
    << "   2   0   0     5421.34     5642.50    100.29 o"
    << "   3   0   0      146.19       92.06     12.78 x"
    << "   4   0   0        1.10       -0.53      0.78 <";
  check_hkl(l, 4, 5642.50, 100.29, nb, "LIST 4");
  l.Insert(0, EmptyString());
  check_hkl(l, 4, 5642.50, 100.29, nb, "LIST 4 after an empty line");
  l.Clear();
  l << "   1   0   0   10.00    1.00   1" << "   2   0   0   20.00    2.00   2";
  check_hkl(l, 2, 20, 2, 2, "HKLF 4 with batch");
  l.Clear();
  l << "   1   0   0   10.00    1.00   1 a" << "   2   0   0   20.00    2.00   2 a";
  if (THklFile::IsList4Line(l[0]) || !THklFile::IsHKLFileLine(l[0])) {
    throw TFunctionFailedException(__OlxSourceInfo, "HKLF 4 with a comment");
  }
  l.Clear();
  l << "1 0 0 10.00 1.00" << "2 0 0 20.00 2.00";
  check_hkl(l, 2, 20, 2, nb, "free format");
}
};  //namespace test
