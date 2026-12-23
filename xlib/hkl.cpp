/******************************************************************************
* Copyright (c) 2004-2011 O. Dolomanov, OlexSys                               *
*                                                                             *
* This file is part of the OlexSys Development Framework.                     *
*                                                                             *
* This source file is distributed under the terms of the licence located in   *
* the root folder.                                                            *
******************************************************************************/

#include "hkl.h"
#include "lst.h"
#include "ins.h"
#include "cif.h"
#include "emath.h"
#include "efile.h"
#include "estrlist.h"
#include "exception.h"
#include "ematrix.h"
#include "symmlib.h"
#include "math/composite.h"

using namespace olx_array;
//..............................................................................
THklFile::THklFile() {
  Basis.I();
  Init();
}
//..............................................................................
THklFile::THklFile(const mat3d& hkl_transformation)
  : Basis(hkl_transformation)
{
  Init();
}
//..............................................................................
void THklFile::Init() {
  Hkl3D = 0;
  HKLF = -1;
}
//..............................................................................
void THklFile::Clear() {
  HKLF = -1;
  Refs.Clear();
  Satellites.Clear();
  SatelliteM.Clear();
  Clear3D();
}
//..............................................................................
void THklFile::UpdateMinMax(const TReflection& r) {
  if (Refs.IsEmpty()) {
    MinHkl = MaxHkl = r.GetHkl();
  }
  else {
    vec3i::UpdateMinMax(r.GetHkl(), MinHkl, MaxHkl);
  }
}
//..............................................................................
void THklFile::Clear3D() {
  if (Hkl3D == 0) {
    return;
  }
  for (int i=MinHkl[0]; i <= MaxHkl[0]; i++) {
    for (int j = MinHkl[1]; j <= MaxHkl[1]; j++) {
      for (int k = MinHkl[2]; k <= MaxHkl[2]; k++) {
        if (Hkl3D->Value(i, j, k) != 0) {
          delete Hkl3D->Value(i, j, k);
        }
      }
    }
  }
  delete Hkl3D;
  Hkl3D = 0;
}
//..............................................................................
olx_object_ptr<TIns> THklFile::LoadFromFile(const olxstr& FN, bool get_ins,
  const olxstr &format)
{
  try {
    TEFile::CheckFileExists(__OlxSourceInfo, FN);
    TStrList SL = TEFile::ReadLines(FN);
    if (SL.IsEmpty()) {
      throw TEmptyFileException(__OlxSrcInfo, FN);
    }
    if (IsHklmFile(FN)) {
      LoadHklmFromStrings(SL);
      // once per file version: the HOS, reap and every refinement re-read it
      static TEFile::FileID logged;
      TEFile::FileID id = TEFile::GetFileID(FN);
      if (id != logged) {
        logged = id;
        int max_m = 0;
        for (size_t i = 0; i < SatelliteM.Count(); i++) {
          max_m = olx_max(max_m, olx_abs(SatelliteM[i]));
        }
        olxstr orders;
        if (max_m == 1) {
          orders = " (|m| = 1)";
        }
        else if (max_m > 1) {
          orders << " (1 <= |m| <= " << max_m << ')';
        }
        TBasicApp::NewLogEntry() << "HKLM: " << Refs.Count()
          << " main reflections, " << Satellites.Count() << " satellites" << orders;
      }
      return olx_object_ptr<TIns>();
    }
    return LoadFromStrings(SL, get_ins, format);
  }
  catch (const TExceptionBase& e) {
    throw TFunctionFailedException(__OlxSourceInfo, e);
  }
}
//..............................................................................
size_t GetCrystalsDataOffset(const TStrList& SL) {
  int i = 0;
  while (i < SL.Count() && SL[i].StartsFrom('#')) {
    i++;
  }
  if (i >= SL.Count() || !SL[i].StartsFromi("READ")) {
    return false;
  }
  while (++i < SL.Count() && SL[i].Equals("END")) {
    continue;
  }
  if (i >= SL.Count() || SL[i].Length() < 30) {
    return false;
  }
  const olxstr& l = SL[i];
  if (l.SubString(0, 4).IsInt() && l.SubString(4, 4).IsInt() &&
    l.SubString(8, 4).IsInt() && l.SubString(12, 10).IsNumber() &&
    l.SubString(22, 8).IsNumber())
  {
    return i;
  }
  return InvalidIndex;
}
//..............................................................................
olx_object_ptr<TIns> THklFile::LoadFromStrings(const TStrList& SL,
  bool get_ins, const olxstr &format)
{
  olx_object_ptr<TIns> rv;
  if (SL.IsEmpty()) {
    return rv;
  }
  try {
    Clear();
    bool free = format.Equals("free"), list4 = false;
    size_t start = 0;
    /* data not in the 3I4,2F8 layout: F9.2 or space-separated columns, or a
    "SHELXL file:" header of a few lines before the fixed columns. Skip to the
    first line that reads as either; a CIF or fcf has none in its first lines
    */
    if (format.IsEmpty() && !IsHKLFileLine(SL[0])) {
      for (; start < SL.Count() && start < 8; start++) {
        if (IsHKLFileLine(SL[start])) {
          break;
        }
        list4 = IsList4Line(SL[start]);
        if (list4 || IsFreeHKLLine(SL[start])) {
          free = true;
          break;
        }
      }
      if (start >= SL.Count() || start >= 8) {
        start = 0;
      }
    }
    if (free) {
      bool HasBatch = false;
      {
        TStrList toks(SL[start], ' ');
        if (toks.Count() == 6 && toks[5].IsInt()) {
          HasBatch = true;
        }
      }
      if (list4) {
        TBasicApp::NewLogEntry() << "HKL: LIST 4 table (h k l Fc^2 Fo^2 sigma), "
          "using Fo^2";
      }
      const size_t I_idx = list4 ? 4 : 3;
      size_t skipped = 0;
      for (size_t i = start; i < SL.Count(); i++) {
        if (list4 && !IsList4Line(SL[i])) {
          if (!SL[i].IsEmpty()) {
            skipped++;
          }
          continue;
        }
        TStrList toks(SL[i], ' ');
        if (toks.Count() < 5 || (HasBatch && toks.Count() < 6)) {
          break;
        }
        TReflection* ref;
        try {
          ref = new TReflection(
            toks[0].ToInt(), toks[1].ToInt(), toks[2].ToInt(),
            toks[I_idx].ToDouble(),
            toks[I_idx + 1].ToDouble());
        }
        catch (const TExceptionBase &) {
          // old: break; - dropped the rest of the file
          // an overflowed column ("011545064  104806"): skip the line
          continue;
        }
        if (HasBatch) {
          ref->SetBatch(toks[5].ToInt());
        }
        if (ref->GetHkl().IsNull()) {
          delete ref;
          break;
        }
        UpdateMinMax(*ref);
        Refs.Add(ref);
        ref->SetTag(Refs.Count());
      }
      if (skipped != 0) {
        TBasicApp::NewLogEntry(logWarning) << skipped <<
          " lines of the LIST 4 table have been ignored";
      }
      return 0;
    }
    TSizeList fl = TSizeList::FromList(TStrList(format, ","),
      FunctionAccessor::MakeConst(&olxstr::ToSizeT));
    size_t crystals_data_off = GetCrystalsDataOffset(SL);
    if (fl.IsEmpty()) {
      size_t crystals_fl = 8;
      if (crystals_data_off != InvalidIndex && crystals_data_off > 2) {
        if (SL[crystals_data_off - 2].Contains("I4,F10.2")) {
          crystals_fl = 10;
        }
      }
      fl << 4 << 4 << 4 << (crystals_data_off == InvalidIndex ? 8 : crystals_fl)  << 8;
    }
    else {
      if (fl.Count() < 5) {
        throw TInvalidArgumentException(__OlxSourceInfo, "line format");
      }
    }
    const size_t fmt_len = olx_sum(fl);
    const size_t fidx2 = fl[0] + fl[1],
      fidx3 = fidx2 + fl[2],
      fidx4 = fidx3 + fl[3],
      fidx5 = fidx4 + fl[4]
      ;
    {  // validate if 'real' HKL, not fcf
      if (crystals_data_off == InvalidIndex && !IsHKLFileLine(SL[start], fl)) {
        TCif cif;
        try {
          cif.LoadFromStrings(SL);
          // find first data block with reflections...
          cif_dp::cetTable* hklLoop = cif.FindLoopGlobal("_refln", true);
          if (hklLoop == 0) {
            // tonto mess?
            hklLoop = cif.FindLoopGlobal("_diffrn_refln", true);
          }
          if (hklLoop == 0) {
            throw TInvalidArgumentException(__OlxSourceInfo,
              "no reflection loop found");
          }
          olx_object_ptr<ref_list> refs = FromCifTable(*hklLoop, Basis);
          if (refs.ok()) {
            Refs = refs->a;
            HKLF = (refs->b ? 4 : 3);
          }
          if (get_ins && cif.FindEntry("_cell_length_a") != 0) {
            rv = new TIns;
            rv->GetRM().Assign(cif.GetRM(), true);
          }
        }
        catch(TExceptionBase& e) {
          olx_object_ptr<ref_list> refs = FromTonto(SL);
          if (!refs.ok()) {
            throw TFunctionFailedException(__OlxSrcInfo, e,
              "unsupported file format");
          }
          Refs = refs->a;
          HKLF = (refs->b ? 4 : 3);
        }
        MaxHkl = vec3i(-100);
        MinHkl = vec3i(100);
        Refs.ForEach(olx_func::make(this, &THklFile::UpdateMinMax));
        return rv;
      }
    }
    bool ZeroRead = false,
      HasBatch = false,
      HasWavelength = false,
      HasExtras = false;
    size_t line_length = crystals_data_off == InvalidIndex ?
      0 : SL[crystals_data_off].Length(),
      i = crystals_data_off == InvalidIndex ? start : crystals_data_off;
    const bool apply_basis = !Basis.IsI();
    size_t removed_cnt = 0;
    const size_t line_cnt = SL.Count();
    Refs.SetCapacity(line_cnt);
    for (; i < line_cnt; i++) {
      const olxstr& line = SL[i];
      if (i == start) {
        line_length = line.Length();
        if (line_length >= fmt_len + 4) {
          HasBatch = true;
          if (line_length >= fmt_len + 12) {
            HasWavelength = true;
            if (line_length >= fmt_len + 20) {
              HasExtras = true;
            }
          }
        }
        else if (line_length < fmt_len) {
          throw TInvalidArgumentException(__OlxSourceInfo, "file content");
        }
      }
      if (line.Length() != line_length) {
        if (!ZeroRead && line.Length() >= fidx3) {
          olxstr s = line.SubString(0, fl[0]).ToInt();
          if (s.IsInt() && s.ToInt() == 0) {
            s = line.SubString(fl[0], fl[1]);
            if (s.IsInt() && s.ToInt() == 0) {
              s = line.SubString(fidx2, fl[2]);
              if (s.IsInt() && s.ToInt() == 0) {
                ZeroRead = true;
                continue;
              }
            }
          }
        }
        if (line_cnt - i > 50 && !ZeroRead) {
          if (crystals_data_off != InvalidIndex) {
            continue;
          }
          TBasicApp::NewLogEntry(logWarning) << (line_cnt - i) <<
            " Lines of the HKL file have been ignored after line #" <<
            (i+1);
        }
        break;
      }
      try {
        int h = line.SubString(0, fl[0]).ToInt(),
          k = line.SubString(fl[0],fl[1]).ToInt(),
          l = line.SubString(fidx2,fl[2]).ToInt();
        if (h == 0 && k == 0 && l == 0) {
          ZeroRead = true;
          continue;
        }
        TReflection* ref = new TReflection(h, k, l, line.SubString(fidx3, fl[3]).ToDouble(),
          line.SubString(fidx4, fl[4]).ToDouble());
        if (HasBatch) {
          ref->SetBatch(line.SubString(fidx5, 4).ToInt());
          if (HasWavelength) {
            ref->SetW(line.SubString(fidx5+4, 8).ToDouble());
            if (HasExtras) {
              ref->SetExtras(line.SubStringFrom(fidx5 + 12));
            }
          }
        }
        ref->SetOmitted(ZeroRead);
        if (apply_basis) {
          vec3d nh = Basis*vec3d(ref->GetHkl());
          vec3i nih = nh.Round<int>();
          if (!nh.Equals(nih, 0.004) || nih.IsNull()) {
            delete ref;
            removed_cnt++;
            continue;
          }
          ref->SetHkl(nih);
        }
        UpdateMinMax(*ref);
        Refs.Add(ref);
        ref->SetTag(Refs.Count());
      }
      catch(const TExceptionBase& e) {
        TBasicApp::NewLogEntry(logInfo) <<
          olxstr("Not an HKL line ") << (i+1) << ", breaking";
        if (line_cnt - i > 50 && !ZeroRead) {
          TBasicApp::NewLogEntry(logWarning) << (line_cnt - i) <<
            " Lines of the HKL file have been ignored after line #" <<
            (i + 1);
        }
        break;
      }
    }
    if (removed_cnt != 0) {
      TBasicApp::NewLogEntry(logError) <<
        "HKL transformation leads to non-integral/invalid Miller indices";
      TBasicApp::NewLogEntry(logError) << "Removed: " << removed_cnt <<
        " invalid reflections";
    }
    if (get_ins && (SL.Count() - i) > 2) {
      TStrList toks = SL.SubListFrom(i).obj();
      bool have_cell = false;
      for (size_t li = 0; li < toks.Count(); li++) {
        if (toks[li].StartsFromi("CELL")) {
          have_cell = true;
          break;
        }
      }
      if (have_cell) {
        olx_object_ptr<TIns> ins(new TIns);
        try {
          ins->LoadFromStrings(toks);
          rv = ins;
        }
        catch (const TExceptionBase& e) {
          TBasicApp::NewLogEntry(logInfo) << "Failed on reading INS from HKL: "
            << e.GetException()->GetFullMessage();
        }
      }
    }
  }
  catch (const TExceptionBase& e)  {
    throw TFunctionFailedException(__OlxSourceInfo, e);
  }
  if (Refs.IsEmpty()) {
    throw TFunctionFailedException(__OlxSourceInfo, "empty reflections file");
  }
  return rv;
}
//..............................................................................
void THklFile::LoadHklmFromStrings(const TStrList& SL) {
  Clear();
  const bool apply_basis = !Basis.IsI();
  size_t removed_cnt = 0, bad_cnt = 0, first_bad = 0;
  for (size_t i = 0; i < SL.Count(); i++) {
    const olxstr& line = SL[i];
    int idx[4], batch = TReflection::NoBatchSet;
    double I, S;
    if (line.Length() >= 32 && line.SubString(0, 4).IsInt() &&
      line.SubString(4, 4).IsInt() && line.SubString(8, 4).IsInt() &&
      line.SubString(12, 4).IsInt() && line.SubString(16, 8).IsNumber() &&
      line.SubString(24, 8).IsNumber())
    {
      for (int j = 0; j < 4; j++) {
        idx[j] = line.SubString(j * 4, 4).ToInt();
      }
      I = line.SubString(16, 8).ToDouble();
      S = line.SubString(24, 8).ToDouble();
      if (line.Length() >= 36 && line.SubString(32, 4).IsInt()) {
        batch = line.SubString(32, 4).ToInt();
      }
    }
    else {
      // tabs and a stray CR count as blanks
      TStrList toks(olxstr(line).Replace('\t', ' ').Replace('\r', ' '), ' ');
      if (toks.IsEmpty()) {
        continue;
      }
      if (toks.Count() < 6 || !toks[0].IsInt() || !toks[1].IsInt() ||
        !toks[2].IsInt() || !toks[3].IsInt() || !toks[4].IsNumber() ||
        !toks[5].IsNumber())
      {
        // before the data a header; after it an unreadable line (an
        // overflowed "********" column, a stray character), skipped and reported
        if (!Refs.IsEmpty() || !Satellites.IsEmpty()) {
          if (bad_cnt++ == 0) {
            first_bad = i;
          }
        }
        continue;
      }
      for (int j = 0; j < 4; j++) {
        idx[j] = toks[j].ToInt();
      }
      I = toks[4].ToDouble();
      S = toks[5].ToDouble();
      if (toks.Count() > 6 && toks[6].IsInt()) {
        batch = toks[6].ToInt();
      }
    }
    vec3i hkl(idx[0], idx[1], idx[2]);
    if (hkl.IsNull() && idx[3] == 0) {
      break;
    }
    // the HKLF matrix applies to the satellites' h too: q must then be given in the new basis
    if (apply_basis) {
      vec3d nh = Basis*vec3d(hkl);
      vec3i nih = nh.Round<int>();
      if (!nh.Equals(nih, 0.004)) {
        removed_cnt++;
        continue;
      }
      hkl = nih;
    }
    TReflection* ref = new TReflection(hkl, I, S, batch);
    if (idx[3] == 0) {
      UpdateMinMax(*ref);
      Refs.Add(ref);
      ref->SetTag(Refs.Count());
    }
    else {
      Satellites.Add(ref);
      ref->SetTag(Satellites.Count());
      SatelliteM.Add(idx[3]);
    }
  }
  if (removed_cnt != 0) {
    TBasicApp::NewLogEntry(logError) <<
      "HKL transformation leads to non-integral/invalid Miller indices";
    TBasicApp::NewLogEntry(logError) << "Removed: " << removed_cnt <<
      " invalid reflections";
  }
  if (bad_cnt != 0) {
    TBasicApp::NewLogEntry(logError) << "HKLM: skipped " << bad_cnt
      << " unreadable line(s), the first is line " << (first_bad + 1)
      << ": '" << SL[first_bad] << '\'';
  }
  if (Refs.IsEmpty()) {
    throw TFunctionFailedException(__OlxSourceInfo,
      "no main reflections (m = 0) in the hklm file: each line needs "
      "h k l m I sigma [batch]");
  }
  HKLF = 4;
}
//..............................................................................
void THklFile::UpdateRef(const TReflection& R, bool update_data) {
  size_t ind = olx_abs(R.GetTag()) - 1;
  if (ind >= Refs.Count()) {
    throw TInvalidArgumentException(__OlxSourceInfo, "reflection tag");
  }
  if (update_data) {
    Refs[ind].SetI(R.GetI());
    Refs[ind].SetS(R.GetS());
  }
  Refs[ind].SetOmitted(R.IsOmitted());
}
//..............................................................................
void THklFile::InitHkl3D() {
  if (Hkl3D != 0) {
    return;
  }
  volatile TStopWatch sw(__FUNC__);
  TArray3D<TRefPList*> &hkl3D = *(new TArray3D<TRefPList*>(MinHkl, MaxHkl));
  for (size_t i=0; i < Refs.Count(); i++) {
    TReflection &r1 = Refs[i];
    TRefPList *&rl = hkl3D(r1.GetHkl());
    if (rl == 0) {
      rl = new TRefPList();
    }
    rl->Add(r1);
  }
  Hkl3D = &hkl3D;
}
//..............................................................................
ConstPtrList<TReflection> THklFile::AllRefs(const vec3i& idx,
  const smatd_list& ml)
{
  InitHkl3D();
  TRefPList rv;
  for (size_t i=0; i < ml.Count(); i++) {
    vec3i mi = TReflection::MulHkl(idx, ml[i]);
    if (!Hkl3D->IsInRange(mi)) {
      continue;
    }
    TRefPList* r = Hkl3D->Value(mi);
    if (r != 0) {
      rv.AddAll(*r);
    }
  }
  return rv;
}
//..............................................................................
void THklFile::Append(TReflection& hkl) {
  UpdateMinMax(hkl);
  hkl.SetTag(Refs.Count());
  Refs.Add(hkl);
}
//..............................................................................
void THklFile::EndAppend() {
  //Refs.QuickSorter.SortSF(Refs, HklCmp);
}
//..............................................................................
void THklFile::Append(const THklFile& hkls)  {
  if( !hkls.RefCount() )  return;
  Append(hkls.Refs);
}
//..............................................................................
void THklFile::SaveToFile(const olxstr& FN, const TRefPList& refs) {
  if (IsHklmFile(FN)) {
    throw TInvalidArgumentException(__OlxSourceInfo,
      "writing three indices over an .hklm file would drop its satellites");
  }
  if (refs.IsEmpty()) {
    return;
  }
  //if (Append && TEFile::Exists(FN)) {
  //  THklFile F;
  //  F.LoadFromFile(FN, false);
  //  F.Append(refs);
  //  F.SaveToFile(FN);
  //}
  TEFile out(FN, "w+b");
  SaveToStream(refs, out);
}
//..............................................................................
void THklFile::SaveToFile(const olxstr& FN, const TRefList& refs) {
  if (IsHklmFile(FN)) {
    throw TInvalidArgumentException(__OlxSourceInfo,
      "writing three indices over an .hklm file would drop its satellites");
  }
  TEFile out(FN, "w+b");
  SaveToStream(refs, out);
}
//..............................................................................
olx_object_ptr<THklFile::ref_list> THklFile::FromCifTable(
  const cif_dp::cetTable &t, const mat3d& basis)
{
  bool intensity = true,
    transform = !basis.IsI();
  TRefList refs;
  olxstr prefix = t.GetName();
  const size_t hInd = t.ColIndex(prefix + "_index_h");
  const size_t kInd = t.ColIndex(prefix + "_index_k");
  const size_t lInd = t.ColIndex(prefix + "_index_l");
  size_t mInd = t.ColIndex(prefix + "_intensity_net");
  size_t sInd = t.ColIndex(prefix + "_intensity_u");
  size_t batch = t.ColIndex(prefix + "_scale_group_code");
  if (mInd == InvalidIndex) {
    mInd = t.ColIndex(prefix + "_F_squared_meas");
    sInd = t.ColIndex(prefix + "_F_squared_sigma");
  }
  if (mInd == InvalidIndex) {
    mInd = t.ColIndex(prefix + "_F_meas");
    sInd = t.ColIndex(prefix + "_F_sigma");
    intensity = false;
  }
  if (mInd == InvalidIndex) {
    mInd = t.ColIndex(prefix + "_intensity_meas");
    sInd = t.ColIndex(prefix + "_intensity_sigma");
  }
  if ((hInd | kInd | lInd | mInd | sInd) == InvalidIndex) {
    throw TInvalidArgumentException(__OlxSourceInfo,
      "could not locate <h k l meas sigma> data");
  }
  bool zero_found = false;
  for (size_t i = 0; i < t.RowCount(); i++) {
    const cif_dp::CifRow& r = t[i];
    TReflection &ref = refs.Add(
      new TReflection(
      r[hInd]->GetStringValue().ToInt(),
      r[kInd]->GetStringValue().ToInt(),
      r[lInd]->GetStringValue().ToInt(),
      r[mInd]->GetStringValue().ToDouble(),
      r[sInd]->GetStringValue().ToDouble())
    );
    if (transform) {
      ref.SetHkl((basis * ref.GetHkl()).Round<int>());
    }
    if (batch != InvalidIndex) {
      ref.SetBatch(r[batch]->GetStringValue().ToInt());
    }
    if (!zero_found && ref.GetHkl().IsNull()) {
      zero_found = true;
      continue;
    }
    ref.SetOmitted(zero_found);
  }
  olx_object_ptr<ref_list> rv(new ref_list);
  rv->a.TakeOver(refs);
  rv->b = intensity;
  return rv;
}
//..............................................................................
olx_object_ptr<THklFile::ref_list> THklFile::FromTonto(const TStrList &l_) {
  /* despite the fact the format is structured, here we do a simplistic parsing
  */
  // make a single line
  TStrList l = l_;
  for (size_t i = 0; i < l.Count(); i++) {
    size_t ci = l[i].FirstIndexOf('!');
    if (ci != InvalidIndex) {
      l[i].SetLength(ci);
    }
    l[i].Replace('\t', ' ')
      .Trim(' ')
      .DeleteSequencesOf(' ');
  }
  olx_object_ptr<ref_list> rv;
  TRefList refs;
  using namespace exparse;
  olxstr data = l.Pack().Text(' ');
  olxstr key_rdata("reflection_data="),
    key_keys("keys="),
    key_data("data=");
  size_t idx = data.IndexOf(key_rdata);
  if (idx == InvalidIndex) {
    return rv;
  }
  idx = data.FirstIndexOf(key_keys, idx+key_rdata.Length());
  if (idx == InvalidIndex) {
    return rv;
  }
  // extract the key legend
  idx = data.FirstIndexOf('{', idx+key_keys.Length());
  if (idx == InvalidIndex) {
    return rv;
  }
  olxstr keys;
  if (!parser_util::parse_brackets(data, keys, idx)) {
    return rv;
  }
  TStrList ktoks(keys, ' ');
  const size_t hi = ktoks.IndexOfi("h=");
  const size_t ki = ktoks.IndexOfi("k=");
  const size_t li = ktoks.IndexOfi("l=");
  size_t fi = ktoks.IndexOfi("f_exp=");
  size_t si = ktoks.IndexOfi("f_sigma=");
  bool intensity;
  if ((fi | si) == InvalidIndex) {
    fi = ktoks.IndexOfi("i_exp=");
    si = ktoks.IndexOfi("i_sigma=");
    intensity = true;
  }
  else {
    intensity = false;
  }
  if ((hi|ki|li|fi|si) == InvalidIndex) {
    return rv;
  }
  idx = data.FirstIndexOfi(key_data, idx);
  if (idx == InvalidIndex) {
    return rv;
  }
  idx = data.FirstIndexOf('{', idx + key_data.Length());
  if (idx == InvalidIndex) {
    return rv;
  }
  olxstr data_data;
  if (!parser_util::parse_brackets(data, data_data, idx)) {
    return rv;
  }
  TStrList dtoks(data_data, ' ');
  if ((dtoks.Count() % ktoks.Count()) != 0) {
    return rv;
  }
  const size_t rc = dtoks.Count() / ktoks.Count();
  for (size_t i = 0; i < rc; i++) {
    size_t off = i*ktoks.Count();
    TReflection &r = refs.AddNew(
      dtoks[off + hi].ToInt(),
      dtoks[off + ki].ToInt(),
      dtoks[off + li].ToInt(),
      dtoks[off + fi].ToDouble(),
      dtoks[off + si].ToDouble()
      );
  }
  rv = new ref_list;
  rv->a.TakeOver(refs);
  rv->b = intensity;
  return rv;
}
//..............................................................................
bool THklFile::IsHKLFileLine(const olxstr& l, const olxstr &format) {
  if (format.IsEmpty()) {
    // F12.2 columns can cut into numbers at the F8.2 positions
    if (l.Length() >= 28 && !IsList4Line(l)) {
      return (l.SubString(0, 4).IsNumber() && l.SubString(4, 4).IsNumber() &&
        l.SubString(8, 4).IsNumber() && l.SubString(12, 8).IsNumber() &&
        l.SubString(20, 8).IsNumber());
    }
    else {
      return false;
    }
  }
  TSizeList fl = TSizeList::FromList(TStrList(format, ","),
    FunctionAccessor::MakeConst(&olxstr::ToSizeT));
  size_t ll = olx_sum(fl);
  if (l.Length() >= ll) {
    size_t idx = 0;
    for (size_t i = 0; i < fl.Count(); i++) {
      if (!l.SubString(idx, fl[i]).IsNumber()) {
        return false;
      }
      idx += fl[i];
    }
    return true;
  }
  return false;
}
//..............................................................................
bool THklFile::IsFreeHKLLine(const olxstr& l) {
  TStrList toks(l, ' ');
  if (toks.Count() != 5 && toks.Count() != 6) {
    return false;
  }
  for (size_t i = 0; i < 5; i++) {
    if (i < 3 ? !toks[i].IsInt() : !toks[i].IsNumber()) {
      return false;
    }
  }
  return true;
}
//..............................................................................
bool THklFile::IsList4Line(const olxstr& l) {
  // shortcut: needs spaces between the indices, use the columns if |hkl| > 99
  TStrList toks(l, ' ');
  if (toks.Count() != 7 || toks[6].Length() != 1 || toks[6].IsNumber()) {
    return false;
  }
  for (size_t i = 0; i < 6; i++) {
    // the '.' tells it from h k l I sigma batch and a comment
    if (i < 3 ? !toks[i].IsInt() :
      !(toks[i].IsNumber() && toks[i].Contains('.')))
    {
      return false;
    }
  }
  return true;
}
//..............................................................................
bool THklFile::IsHKLFileLine(const olxstr& l, const TSizeList &format) {
  size_t idx = 0;
  for (size_t i = 0; i < format.Count(); i++) {
    if (idx + format[i] > l.Length()) {
      return false;
    }
    if (!l.SubString(idx, format[i]).IsNumber()) {
      return false;
    }
    idx += format[i];
  }
  return true;
}
//..............................................................................
