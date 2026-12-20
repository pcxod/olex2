/******************************************************************************
* Copyright (c) 2004-2024 O. Dolomanov, OlexSys                               *
*                                                                             *
* This file is part of the OlexSys Development Framework.                     *
*                                                                             *
* This source file is distributed under the terms of the licence located in   *
* the root folder.                                                            *
******************************************************************************/

#include "analysis.h"
#include "equeue.h"
#include "auto.h"
#include "eset.h"
#include "symmparser.h"

using namespace olx_analysis;

//.............................................................................
double alg::mean_peak(const TCAtomPList &peaks) {
  double v = 0;
  size_t cnt = 0;
  for (size_t i=0; i < peaks.Count(); i++) {
    if (peaks[i]->IsDeleted()) {
      continue;
    }
    cnt++;
    v += peaks[i]->GetQPeak();
  }
  return (cnt > 1 ? v/cnt : v);
}
//.............................................................................
double alg::mean_u_eq(const TCAtomPList &atoms) {
  double v = 0;
  size_t cnt = 0;
  for (size_t i=0; i < atoms.Count(); i++) {
    if (atoms[i]->IsDeleted() || atoms[i]->GetType().z < 2) {
      continue;
    }
    cnt++;
    v += atoms[i]->GetUiso();
  }
  return (cnt > 1 ? v/cnt : v);
}
//.............................................................................
olxstr alg::formula(const TCAtomPList &atoms, double mult) {
  ElementPList elements;
  ContentList cl;
  for (size_t i = 0; i < atoms.Count(); i++) {
    const cm_Element& elm = atoms[i]->GetType();
    if (atoms[i]->IsDeleted() || elm == iQPeakZ) {
      continue;
    }
    const size_t ind = elements.IndexOf(elm);
    if (ind == InvalidIndex) {
      cl.AddNew(elm, atoms[i]->GetOccu()*mult);
      elements.Add(elm);
    }
    else {
      cl[ind] += atoms[i]->GetOccu()*mult;
    }
  }
  XElementLib::SortContentList(cl);
  olxstr rv;
  for (size_t i = 0; i < cl.Count(); i++) {
    rv << cl[i].element->symbol;
    if (olx_abs(cl[i].count - 1.0) > 1e-3) {
      rv << olxstr::FormatFloat(3, cl[i].count).TrimFloat();
    }
    if ((i + 1) < cl.Count()) {
      rv << ' ';
    }
  }
  return rv;
}
//.............................................................................
olxstr alg::label(const TCAtomPList &atoms, const olxstr &sp) {
  olxstr_buf rv;
  if (atoms.IsEmpty()) {
    return rv;
  }
  for( size_t i=0; i < atoms.Count(); i++ ) {
    rv << sp << atoms[i]->GetResiLabel();
  }
  return olxstr(rv).SubStringFrom(sp.Length());
}
//.............................................................................
olxstr alg::label(const TCAtomGroup &atoms, const olxstr &sp) {
  olxstr_buf rv;
  if (atoms.IsEmpty()) {
    return rv;
  }
  RefinementModel &rm = *atoms[0].GetAtom()->GetParent()->GetRefMod();
  for( size_t i=0; i < atoms.Count(); i++ ) {
    rv << sp << atoms[i].GetFullLabel(rm);
  }
  return olxstr(rv).SubStringFrom(sp.Length());
}
//.............................................................................
const cm_Element &alg::find_heaviest(const TCAtomPList &atoms) {
  if (atoms.IsEmpty())
    return XElementLib::GetByIndex(iQPeakIndex);
  size_t ind=0;
  for (size_t i=1; i < atoms.Count(); i++) {
    if (atoms[i]->GetType().z > atoms[ind]->GetType().z) {
      ind = i;
    }
  }
  return atoms[ind]->GetType();
}
//.............................................................................
bool alg::check_geometry(const TCAtom &a, const cm_Element &e) {
  double diff = rate_envi(a.GetParent()->GetLattice().GetUnitCell(),
    a.ccrd(), e.r_bonding+1.3) -
      rate_envi(a.GetParent()->GetLattice().GetUnitCell(),
      a.ccrd(), a.GetType().r_bonding+1.3);
  return diff > -0.05;
}
//.............................................................................
bool alg::check_connectivity(const TCAtom &a, const cm_Element &e) {
  size_t cc = 0, metal_c = 0;
  size_t halogen_c = 0, calcogen_c = 0, oxygen_c = 0,
    nitrogen_c = 0;
  for (size_t i=0; i < a.AttachedSiteCount(); i++) {
    TCAtom &aa = a.GetAttachedAtom(i);
    if (aa.GetType() != iQPeakZ && aa.IsAvailable()) {
      cc++;
      if (XElementLib::IsMetal(aa.GetType())) {
        metal_c++;
      }
      else if (XElementLib::IsHalogen(aa.GetType())) {
        halogen_c++;
      }
      else if (XElementLib::IsChalcogen(aa.GetType())) {
        calcogen_c ++;
        if (aa.GetType() == iOxygenZ) {
          oxygen_c++;
        }
      }
      else if (aa.GetType() == iNitrogenZ) {
        nitrogen_c ++;
      }
    }
  }
  if (e == iHydrogenZ) {
    return cc == 1;
  }
  if (XElementLib::IsMetal(e)) {
    if (cc <= 1) {
      return false;
    }
    if (cc == 2) {
      return XElementLib::IsTtransitionalGroup(1, e);
    }
  }
  else {
    cc -= metal_c;
    if (XElementLib::IsChalcogen(e)) {
      if (e == iOxygenZ) {
        if (halogen_c > 1 || (halogen_c == 1 && cc > 1)) {
          return false;
        }
        if (a.IsRingAtom()) {
          return cc <= 2 && calcogen_c == 0;
        }
        return cc <= 2 && (oxygen_c < 2 && calcogen_c < 3);
      }
      return cc > 0;
    }
    if (XElementLib::IsHalogen(e)) {
      cc -= halogen_c; // I3 I-Cl-I etc
      if (e.z == iChlorineZ) { // ClO4 etc
        cc -= oxygen_c;
      }
      else { // BrSe3 is common
        cc -= (calcogen_c - oxygen_c);
      }
      return cc <= 1;
    }
    if (XElementLib::IsGroup4(e)) {
      return cc > 0 || metal_c > 1; // carbides?
    }
    if (XElementLib::IsGroup5(e) && e != iNitrogenZ) {
      return cc > 0;
    }
    if (e == iNitrogenZ && a.IsRingAtom()) {
      return nitrogen_c < 2;
    }
  }
  return true;
}
//.............................................................................
ConstArrayList<size_t> alg::find_hetero_indices(const TCAtomPList &atoms,
  const cm_Element *re)
{
  const short z = (re == NULL ? iCarbonZ : re->z);
  return &olx_list_filter::FilterIndices(
    atoms,
    *(new TArrayList<size_t>),
    olx_alg::olx_not(TCAtom::TypeAnalyser(z)));
}
//.............................................................................
double alg::rate_envi(const TUnitCell &uc, const vec3d& fcrd, double r) {
  TArrayList<olx_pair_t<TCAtom const*, vec3d> > res;
  uc.FindInRangeAC(fcrd, 1e-2, r, res);
  const vec3d center = uc.GetLattice().GetAsymmUnit().Orthogonalise(fcrd);
  for (size_t j = 0; j < res.Count(); j++) {
    if (res[j].GetA()->GetType() < 2) {
      res.Delete(j--);
    }
  }
  double wght = 1;
  if (res.Count() > 1) {
    double awght = 1. / (res.Count()*(res.Count() - 1));
    for (size_t j = 0; j < res.Count(); j++) {
      if (res[j].GetB().QLength() < 0.8) {
        wght -= 0.5 / res.Count();
      }
      for (size_t k = j + 1; k < res.Count(); k++) {
        double cang = (res[j].GetB() - center).CAngle(res[k].GetB() - center);
        if (cang > 0.588) { // less than 56 degrees
          wght -= awght;
        }
      }
    }
  }
  else if (res.Count() == 1) {  // just one bond
    if (res[0].GetB().QLength() < 0.8) {
      wght = 0;
    }
  }
  //else  // no bonds, cannot say anything
  //  wght = 0;
  return wght;
}
//.............................................................................
//.............................................................................
ConstSortedElementPList helper::get_user_elements() {
  TXApp& xapp = TXApp::GetInstance();
  const ContentList& cl = xapp.XFile().GetRM().GetUserContent();
  SortedElementPList rv;
  for (size_t i = 0; i < cl.Count(); i++) {
    rv.AddUnique(cl[i].element);
  }
  return rv;
}
//.............................................................................
void helper::reset_u(TCAtom &a, double r) {
  a.SetUiso(r);
  if (a.GetEllipsoid() != 0) {
    a.GetEllipsoid()->ToSpherical(r);
  }
}
//.............................................................................
bool helper::delete_atom(TCAtom &a) {
  if (a.IsFixedType()) {
    return false;
  }
  a.SetDeleted(true);
  TPtrList<TAfixGroup> ags;
  if (a.GetDependentAfixGroup() != 0) {
    ags.Add(a.GetDependentAfixGroup());
  }
  for (size_t i = 0; i < a.DependentHfixGroupCount(); i++) {
    ags.Add(a.GetDependentHfixGroup(i));
  }
  for (size_t i=0; i < ags.Count(); i++) {
    for (size_t j = 0; j < ags[i]->Count(); j++) {
      delete_atom((*ags[i])[j]);
    }
  }
  return true;
}
//.............................................................................
size_t helper::get_demoted_index(const cm_Element &e, const SortedElementPList &elms) {
  size_t idx = elms.IndexOf(e);
  if (idx == InvalidIndex) {
    for (size_t i=0; i < elms.Count(); i++) {
      if (elms[i]->z > e.z) {
        if (i == 0) {
          return InvalidIndex;
        }
        if (i > 0 && elms[i - 1]->z == iHydrogenZ) {
          return InvalidIndex;
        }
        return i;
      }
    }
    return InvalidIndex;
  }
  else {
    if ((idx == 1 && elms[0]->z == iHydrogenZ) || idx == 0) {
      return InvalidIndex;
    }
    return idx;
  }
}
//.............................................................................
bool helper::can_demote(const cm_Element &e, const SortedElementPList &elms) {
  return get_demoted_index(e, elms) != InvalidIndex;
}
//.............................................................................
bool helper::can_demote(const TCAtom &a, const SortedElementPList &elms) {
  const bool return_any = !alg::check_connectivity(a, a.GetType());
  size_t idx = elms.IndexOf(a.GetType());
  if (idx == InvalidIndex) {
    for (size_t i=0; i < elms.Count(); i++) {
      if (elms[i]->z > a.GetType().z) {
        if (i == 0) {
          return false;
        }
        if (i > 0 && elms[i - 1]->z == iHydrogenZ) {
          return false;
        }
        if (return_any || alg::check_connectivity(a, *elms[i])) {
          return true;
        }
      }
    }
    return false;
  }
  else {
    if (idx == 0) {
      return false;
    }
    for (size_t i=idx-1; i != InvalidIndex; i--) {
      if (elms[i]->z == iHydrogenZ) {
        return false;
      }
      if (return_any || alg::check_connectivity(a, *elms[i])) {
        return true;
      }
    }
    return false;
  }
}
//.............................................................................
//.............................................................................
void peaks::range::delete_all() {
  for (size_t i=0; i < peaks.Count(); i++)
    peaks[i]->SetDeleted(true);
}
//.............................................................................
//.............................................................................
ConstTypeList<peaks::range> peaks::analyse(const TCAtomPList &_peaks) {
  TTypeList<range> ranges;
  if (_peaks.IsEmpty()) {
    return ranges;
  }
  TCAtomPList peaks = _peaks;
  QuickSorter::SortSF(peaks, peak_sort);
  if (!peaks.IsEmpty()) {
    ranges.AddNew().peaks.Add(peaks.GetLast());
  }
  for (size_t i=peaks.Count()-2; i != InvalidIndex; i--) {
    TCAtomPList &range = ranges.GetLast().peaks;
    TCAtom *cmpr = range.GetLast();
    if (peaks[i]->GetQPeak() / cmpr->GetQPeak() < 1.25 &&
      peaks[i]->GetQPeak() / range[0]->GetQPeak() < 2)
    {
      range.Add(peaks[i]);
    }
    else {
      ranges.AddNew().peaks.Add(peaks[i]);
    }
  }
  return ranges;
}
//.............................................................................
ConstPtrList<TCAtom> peaks::extract(TAsymmUnit &au,
    bool *_all_peaks)
{
  bool all_peaks = true;
  TCAtomPList peaks;
  peaks.SetCapacity(au.AtomCount());
  for (size_t i=0; i < au.AtomCount(); i++) {
    TCAtom &a = au.GetAtom(i);
    if (a.IsDeleted()) {
      continue;
    }
    if (a.GetType() == iQPeakZ) {
      peaks.Add(a);
    }
    else {
      all_peaks = false;
    }
  }
  if (_all_peaks != 0) {
    *_all_peaks = all_peaks;
  }
  return peaks;
}
//.............................................................................
peaks::result peaks::analyse_full(TAsymmUnit &au) {
  peaks::result res;
  TCAtomPList peaks = extract(au, &res.only_peaks);
  res.mean_peak = alg::mean_peak(peaks);
  res.peak_count = peaks.Count();
  res.peak_ranges = analyse(peaks);
  return res;
}
//.............................................................................
TCAtomPList &peaks::proximity_clean(TCAtomPList &peaks) {
  if (peaks.IsEmpty()) {
    return peaks;
  }
  const TAsymmUnit &au = *peaks[0]->GetParent();
  for (size_t i=0; i < peaks.Count(); i++) {
    if (peaks[i]->IsDeleted()) {
      continue;
    }
    for (size_t si=0; si < peaks[i]->AttachedSiteCount(); si++) {
      TCAtom::Site &st = peaks[i]->GetAttachedSite(si);
      double d = au.Orthogonalise(
        peaks[i]->ccrd()-st.matrix*st.atom->ccrd()).Length();
      if (d < 0.95) {
        if (st.atom->GetType() == iQPeakZ) {
          if (peaks[i]->GetQPeak() < st.atom->GetQPeak()) {
            peaks[i]->SetDeleted(true);
          }
          else {
            st.atom->SetDeleted(true);
          }
        }
        else {
          peaks[i]->SetDeleted(true);
        }
      }
      if (peaks[i]->IsDeleted()) {
        break;
      }
    }
  }
  return peaks.Pack(TCAtom::FlagsAnalyser(catom_flag_Deleted));
}
//.............................................................................
//.............................................................................
void fragments::tree_node::reverse() {
  olx_reverse(trunk);
  trunk.ForEach(ACollectionItem::IndexTagSetter());
  sort();
}
//.............................................................................
//.............................................................................
vec3d fragments::cart_ring::calc_center() const {
  vec3d cent;
  for (size_t i = 0; i < atoms.Count(); i++) {
    cent += atoms[i].xyz;
  }
  return (cent /= atoms.Count());
}
//.............................................................................
fragments::cart_plane fragments::cart_ring::calc_plane() const {
  cart_plane cp;
  cp.center = calc_center();
  mat3d m;
  for (size_t i = 0; i < atoms.Count(); i++) {
    const vec3d t = (atoms[i].xyz - cp.center);
    m[0][0] += (t[0] * t[0]);
    m[0][1] += (t[0] * t[1]);
    m[0][2] += (t[0] * t[2]);
    m[1][1] += (t[1] * t[1]);
    m[1][2] += (t[1] * t[2]);
    m[2][2] += (t[2] * t[2]);
  }
  m[1][0] = m[0][1];
  m[2][0] = m[0][2];
  m[2][1] = m[1][2];
  mat3d normals;
  mat3d::EigenValues(m, normals.I());
  int mi = 0;
  if (m[1][1] < m[mi][mi]) {
    mi = 1;
  }
  if (m[2][2] < m[mi][mi]) {
    mi = 2;
  }
  cp.normal = normals[mi];
  cp.rmsd = sqrt(olx_max(0, m[mi][mi]));
  return cp;
}
//.............................................................................
bool fragments::cart_ring::is_regular() const {
  vec3d cent = calc_center();
  double avAng = 2 * M_PI / atoms.Count(),
    avDis = 0;
  for (size_t i = 0; i < atoms.Count(); i++) {
    avDis += cent.DistanceTo(atoms[i].xyz);
  }
  avDis /= atoms.Count();
  for (size_t i = 0; i < atoms.Count(); i++) {
    double d = cent.DistanceTo(atoms[i].xyz);
    if (olx_abs(d - avDis) > 0.2) {
      return false;
    }
  }
  for (size_t i = 0; i < atoms.Count(); i++) {
    vec3d a = atoms[i].xyz, b;
    if ((i + 1) == atoms.Count()) {
      b = atoms[0].xyz;
    }
    else {
      b = atoms[i + 1].xyz;
    }
    a -= cent;
    b -= cent;
    double ca = a.CAngle(b);
    if (ca < -1) {
      ca = -1;
    }
    if (ca > 1) {
      ca = 1;
    }
    ca = acos(ca);
    if (olx_abs(ca - avAng) > 5. / M_PI) {
      return false;
    }
  }
  return true;
}
//.............................................................................
//.............................................................................
bool fragments::ring::is_leq(const ring &r) const {
  atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, false));
  r.atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, true));
  for (size_t i = 0; i < atoms.Count(); i++) {
    if (!atoms[i]->IsProcessed()) {
      return false;
    }
  }
  return true;
}
//.............................................................................
bool fragments::ring::is_fused_with(const ring &r) const {
  atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, false));
  r.atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, true));
  size_t prev_ind=InvalidIndex;
  for (size_t i=0; i < atoms.Count(); i++) {
    if (atoms[i]->IsProcessed()) {
      if (prev_ind != InvalidIndex) {
        if (i == prev_ind + 1 || (prev_ind == 0 && i == atoms.Count() - 1)) {
          return true;
        }
      }
      prev_ind = i;
    }
  }
  return false;
}
//.............................................................................
bool fragments::ring::merge(ring &r) {
  atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, false));
  r.atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, true));
  TSizeList tii, tai;
  for (size_t i = 0; i < atoms.Count(); i++) {
    if (atoms[i]->IsProcessed()) {
      tii << i;
    }
  }
  if (tii.Count() != 2) {
    return false;
  }

  atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, false));
  for (size_t i = 0; i < r.atoms.Count(); i++) {
    if (!r.atoms[i]->IsProcessed()) {
      tai << i;
    }
  }
  if (tii[0] == 0 && tii[1] == atoms.Count() - 1) {
    ;//atoms.ShiftR(1);
  }
  else if (tii[0] + 1 == tii[1]) {
    atoms.ShiftL(tii[0] + 1);
  }
  else {
    return false;
  }

  if (tai[0] == 0 && tai[1] == r.atoms.Count() - 1) {
    r.atoms.ShiftR(1);
  }
  else if (tai[0] + 1 == tai[1]) {
    r.atoms.ShiftL(tai[0]);
  }
  else {
    return false;
  }
  if (atoms[0] != r.atoms[1]) {
    atoms.AddAll(r.atoms.SubListFrom(2));
  }
  else
    atoms.AddAll(olx_list_reverse::MakeConst(r.atoms.SubListFrom(2)));
  for (size_t i=0; i < r.substituents.Count(); i++) {
    if (!r.substituents[i].atoms[0]->IsProcessed()) {
      substituents.AddCopy(r.substituents[i]);
    }
  }
  fused_count++;
  return true;
}
//.............................................................................
int fragments::ring::Compare(const ring &r) const {
  int d = olx_cmp(atoms.Count(), r.atoms.Count());
  if (d != 0) {
    return d;
  }
  d = olx_cmp(substituents.Count(), r.substituents.Count());
  if (d != 0) {
    return d;
  }
  if (substituents.IsEmpty()) {
    return 0;
  }
  return substituents[0].Compare(r.substituents[0]);
}
//.............................................................................
fragments::cart_ring fragments::ring::to_cart() const {
  cart_ring r;
  if (atoms.IsEmpty()) {
    return r;
  }
  TAsymmUnit &au = *atoms[0]->GetParent();
  smatd m = smatd::Identity();
  r.atoms.Add(new cart_atom(atoms[0], au.Orthogonalise(atoms[0]->ccrd()), m));
  for (size_t i = 1; i < atoms.Count(); i++) {
    TCAtom &pa = *atoms[i - 1];
    bool found = false;
    for (size_t j = 0; j < pa.AttachedSiteCount(); j++) {
      TCAtom::Site &s = pa.GetAttachedSite(j);
      if (s.atom == atoms[i]) {
        m *= s.matrix;
        found = true;
        break;
      }
    }
    if (!found) {
      TBasicApp::NewLogEntry() << alg::label(atoms, ' ');
      throw TFunctionFailedException(__OlxSourceInfo, "disconnected ring");
    }
    else {
      r.atoms.Add(new cart_atom(atoms[i], au.Orthogonalise(m*atoms[i]->ccrd()), m));
#ifdef _DEBUG
      double d = r[i].xyz.DistanceTo(r[i - 1].xyz);
      if (d > 3) {
        TBasicApp::NewLogEntry() << d << ": " << r[i].atom.GetLabel() <<
          '-' << r[i-1].atom.GetLabel();
      }
#endif
    }
  }
  return r;
}
//.............................................................................
//.............................................................................
int fragments::ring::substituent::Compare(
  const fragments::ring::substituent &s) const
{
  int r = olx_cmp(ring_count, s.ring_count);
  if (r != 0) {
    return r;
  }
  if (ring_count == 1) {
    r = -olx_cmp(atoms.Count(), s.atoms.Count());
    if (r != 0) {
      return r;
    }
  }
  r = olx_cmp(alg::find_heaviest(atoms).z, alg::find_heaviest(s.atoms).z);
  if (r != 0) {
    return r;
  }
  return olx_cmp(atoms.Count(), s.atoms.Count());
}
//.............................................................................
//.............................................................................
//.............................................................................
void fragments::fragment::mask_neighbours(const TCAtomPList &atoms, index_t at,
  index_t nt)
{
  for (size_t i = 0; i < atoms.Count(); i++) {
    TCAtom &a = *atoms[i];
    for (size_t j = 0; j < a.AttachedSiteCount(); j++) {
      a.GetAttachedAtom(j).SetTag(nt);
    }
  }
  for (size_t i = 0; i < atoms.Count(); i++) {
    atoms[i]->SetTag(at);
  }
}
//.............................................................................
size_t fragments::fragment::get_neighbour_count(const TCAtom &a) {
  size_t rv = 0;
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    TCAtom &aa = a.GetAttachedAtom(i);
    if (!aa.IsAvailable() || aa.GetType().z < 0) {
      continue;
    }
    rv++;
  }
  return rv;
}
//.............................................................................
size_t fragments::fragment::get_neighbour_count(const TCAtom& a, index_t t) {
  size_t rv = 0;
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    TCAtom& aa = a.GetAttachedAtom(i);
    if (!aa.IsAvailable() || aa.GetType().z < 0 || aa.GetTag() != t) {
      continue;
    }
    rv++;
  }
  return rv;
}
//.............................................................................
void fragments::fragment::order_list(TCAtomPList &inp) {
  sorted::PrimitiveAssociation<short, TCAtomPList> zo;
  for (size_t i = 0; i < inp.Count(); i++) {
    size_t idx = zo.IndexOf(inp[i]->GetType().z);
    if (idx == InvalidIndex) {
      zo.Add(inp[i]->GetType().z, TCAtomPList()).Value.Add(inp[i]);
    }
    else {
      zo.GetValue(idx).Add(inp[i]);
    }
  }
  mask_neighbours(inp, 1, 0);
  for (size_t i = 0; i < zo.Count(); i++) {
    TCAtomPList &l = zo.GetValue(i);
    TSizeList bc(l.Count());
    for (size_t j = 0; j < l.Count(); j++) {
      bc[j] = get_neighbour_count(*l[j], 1);
    }
    QuickSorter::Sort(bc, TPrimitiveComparator(), SyncSortListener::MakeSingle(l));
  }
  size_t idx = 0;
  for (size_t i = 0; i < zo.Count(); i++) {
    TCAtomPList &l = zo.GetValue(zo.Count()-i-1);
    // reverse here - guessing that more bonds is more unique
    for (size_t j = 0; j < l.Count(); j++) {
      inp[idx++] = l[l.Count()-j-1];
    }
  }
}
//.............................................................................
const TTypeList<olx_pair_t<vec3d, size_t> > &
  fragments::fragment::build_coordinates_ext() const
{
  if (atoms_.IsEmpty() || !crds_.IsEmpty()) {
    return crds_;
  }
  crds_.SetCapacity(atoms_.Count());
  const TAsymmUnit& au = *atoms_[0]->GetParent();
  for (size_t i = 0; i < atoms_.Count(); i++) {
    const TCAtom& a = *atoms_[i];
    if (!a.IsAvailable()) {
      continue;
    }
    crds_.AddNew(au.Orthogonalise(a.ccrd()), a.GetId());
  }
  if (generators.Count() > 1) { // grow missing coordinates
    crds_.SetCapacity(crds_.Count()*(generators.Count()));
    const size_t crds_cnt = crds_.Count();
    for (size_t i=1; i < generators.Count(); i++) {
      for (size_t j=0; j < crds_cnt; j++) {
        vec3d v = au.Orthogonalise(
          generators[i]*au.GetAtom(crds_[j].b).ccrd());
        bool uniq = true;
        for (size_t k=0; k < crds_.Count(); k++) {
          if (crds_[k].a.Equals(v, 1e-3)) {
            uniq = false;
            break;
          }
        }
        if (uniq) {
          crds_.AddNew(v, crds_[j].b);
        }
      }
    }
  }
  return crds_;
}
//.............................................................................
void fragments::fragment::init_generators() {
  if (atoms_.IsEmpty()) {
    return;
  }
  if (atoms_[0]->GetParent()->HasLattice()) {
    generators.AddCopyAll(
      atoms_[0]->GetParent()->GetLattice().GetFragmentGrowMatrices(atoms_,
      true, &polymeric));
  }
}
//.............................................................................
bool fragments::fragment::is_disjoint() const {
  depth_first_tags();
  for (size_t i = 0; i < atoms_.Count(); i++) {
    if (atoms_[i]->GetTag() == -1) {
      return true;
    }
  }
  return false;
}
//.............................................................................
bool fragments::fragment::is_regular() const {
  size_t ci = find_central_index();
  if (ci == InvalidIndex) {
    return false;
  }
  vec3d_list crds = build_coordinates();
  if (crds.Count() < 3) {
    return true;
  }
  if (crds.Count() == 3) { // check if 180 +- 10 degrees, linear arrangement
    TSizeList indices(3, olx_list_init::index());
    indices.Remove(ci);
    double ca = (crds[indices[0]]-crds[ci]).CAngle(crds[indices[1]]-crds[ci]);
    return (ca+1) < 0.03;
  }
  else if (crds.Count() == 4) { // check flat or tetrahedral arrangement
    TSizeList indices(4, olx_list_init::index());
    indices.Remove(ci);
    vec3d cnt = (crds[indices[0]]+crds[indices[1]]+crds[indices[2]])/3;
    vec3d rc = crds[ci]-cnt;
    // check rc to perepheral atoms is 90 +- 10 (if not flat)
    if (rc.Length() > 0.1) {
      for (size_t i=0; i < 3; i++) {
        double ca = (crds[indices[i]]-cnt).CAngle(rc);
        if (olx_abs(ca) > 0.17) {
          return false;
        }
      }
    }
    // finally - check the angles...
    vec3d v1 = crds[indices[0]]-cnt;
    // cos 120 = -0.5, +- 10
    if ((v1.CAngle(crds[indices[1]] - cnt) + 0.5) > 0.16) {
      return false;
    }
    if ((v1.CAngle(crds[indices[2]] - cnt) + 0.5) > 0.16) {
      return false;
    }
    return true;
  }
  // some spherical arrangement test
  else if (crds.Count() == 5 || crds.Count() == 7) {
    TSizeList indices(crds.Count(), olx_list_init::index());
    indices.Remove(ci);
    vec3d cnt = olx_mean(indices, IndexAccessor::MakeConst(crds));
    // check central atom is nearby the geometrical center
    if (cnt.DistanceTo(crds[ci]) > 0.1) {
      return false;
    }
    if (crds.Count() == 5) {
      for (size_t i=0; i < indices.Count(); i++) {
        vec3d pv = (crds[indices[i]]-crds[ci]);
        for (size_t j=i+1; j < indices.Count(); j++) {
          double ca = pv.CAngle((crds[indices[j]]-crds[ci]));
          if (olx_abs(ca + 1. / 3) > 0.16) { // cos(THA) = -1./3, +- 10
            return false;
          }
        }
      }
      return true;
    }
    else {
      size_t a90_cnt=0, a180_cnt=0;
      for (size_t i=0; i < indices.Count(); i++) {
        vec3d pv = (crds[indices[i]]-crds[ci]);
        for (size_t j=i+1; j < indices.Count(); j++) {
          double ca = pv.CAngle((crds[indices[j]]-crds[ci]));
          if (olx_abs(ca) < 0.17) { // 90 +- 10
            a90_cnt++;
          }
          else if ((ca + 1) < 0.03) { // 180 +- 10
            a180_cnt++;
          }
          else {
            return false;
          }
        }
      }
      return a180_cnt == 3;
    }
  }
  return false;
}
//.............................................................................
size_t fragments::fragment::find_central_index() const {
  size_t idx = InvalidIndex;
  for (size_t i=0; i < atoms_.Count(); i++) {
    size_t sc = atoms_[i]->AttachedSiteCount();
    if (sc >= atoms_.Count() - 1 && sc != 1) {
      idx = i;
    }
    else if (sc != 1) {
      return InvalidIndex;
    }
  }
  return idx;
}
//.............................................................................
bool fragments::fragment::is_flat() const {
  if (atoms_.IsEmpty()) {
    return true;
  }
  vec3d_list crds = build_coordinates();
  if (crds.Count() <= 3) {
    return true;
  }
  else {
    TArrayList<olx_pair_t<vec3d, double> > points(crds.Count());
    for (size_t i=0; i < crds.Count(); i++) {
      points[i].a = crds[i];
      points[i].b = 1;
    }
    plane::mean<>::out po = plane::mean<>::calc(crds);
    return po.rms[0] < 0.05;
  }
}
//.............................................................................
void fragments::fragment::depth_first_tag(TCAtom &a, index_t v) {
  a.SetTag(v);
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    TCAtom &aa = a.GetAttachedAtom(i);
    if (aa.GetTag() != -1) {
      continue;
    }
    depth_first_tag(aa, v + 1);
  }
}
//.............................................................................
void fragments::fragment::depth_first_tags(const TCAtomPList &atoms) {
  if (atoms.IsEmpty()) {
    return;
  }
  atoms.ForEach(ACollectionItem::TagSetter(-1));
  depth_first_tag(*atoms[0], 0);
}
//.............................................................................
void fragments::fragment::breadth_first_tags(const TCAtomPList &atoms,
  size_t start, TCAtomPList *ring_atoms)
{
  if (atoms.IsEmpty()) {
    return;
  }
  atoms.ForEach(ACollectionItem::TagSetter(-1));
  TQueue<TCAtom*> queue;
  if (start >= atoms.Count()) {
    start = 0;
  }
  queue.Push(atoms[start]);
  queue.Push(0);
  index_t tv = 0;
  while (!queue.IsEmpty()) {
    TCAtom *a = queue.Pop();
    if (a == 0) {
      if (queue.IsEmpty()) {
        break;
      }
      tv++;
      queue.Push(0);
      continue;
    }
    if (a->GetTag() != -1) {
      if (a->GetTag() >= tv) {
        a->SetRingAtom(true);
        if (ring_atoms != 0) {
          ring_atoms->AddUnique(a);
        }
      }
      continue;
    }
    a->SetTag(tv);
    for (size_t i=0; i < a->AttachedSiteCount(); i++) {
      TCAtom::Site &st = a->GetAttachedSite(i);
      if (!st.atom->IsAvailable()) {
        continue;
      }
      if (st.atom->GetTag() == -1) {
        queue.Push(st.atom);
      }
      else if (st.atom->GetTag() >= tv) {
        st.atom->SetRingAtom(true);
        if (ring_atoms != 0) {
          ring_atoms->AddUnique(st.atom);
        }
      }
    }
  }
}
//.............................................................................
void fragments::fragment::init_rings(TTypeList<fragments::ring> &rings) const {
  for (size_t i=0; i < rings.Count(); i++) {
    init_ring(i, rings);
    QuickSorter::Sort(rings[i].substituents);
    TArrayList<size_t> hi = alg::find_hetero_indices(rings[i].atoms);
    if (hi.Count() == 1 ) {
      rings[i].atoms.ShiftL(hi[0]);
      // minimise the subs indices by changing the direction if neeeded
      if (!rings[i].substituents.IsEmpty()) {
        rings[i].atoms.ForEach(ACollectionItem::IndexTagSetter());
        bool last_smallest=true;
        for (size_t j=0; j < rings[i].substituents.Count()-1; j++) {
          if (rings[i].substituents.GetLast().atoms[0]->GetTag() >
              rings[i].substituents[j].atoms[0]->GetTag())
          {
            last_smallest = false;
            break;
          }
        }
        if (!last_smallest ||
          ((size_t)rings[i].substituents.GetLast().atoms[0]->GetTag() >
            rings[i].atoms.Count()/2))
        {
          rings[i].reverse();
        }
      }
    }
    else {
      if (!rings[i].substituents.IsEmpty()) {
        QuickSorter::Sort(rings[i].substituents);
        // align atoms to start from the 'heaviest' substituent
        rings[i].atoms.ForEach(ACollectionItem::IndexTagSetter());
        rings[i].atoms.ShiftL(rings[i].substituents.GetLast().atoms[0]->GetTag());
      }
    }
  }
  QuickSorter::Sort(rings);
}
//.............................................................................
void fragments::fragment::init_ring(size_t i, TTypeList<ring> &rings) const {
  if (atoms_.IsEmpty()) {
    return;
  }
  atoms_.ForEach(ACollectionItem::TagSetter(-1));
  ring &r = rings[i];
  r.substituents.Clear();
  TQueue<TCAtom*> queue;
  for (size_t i = 0; i < rings.Count(); i++) {
    rings[i].atoms.ForEach(ACollectionItem::TagSetter(-2));
  }
  for (size_t i = 0; i < r.atoms.Count(); i++) {
    queue.Push(r.atoms[i])->SetTag(-1);
  }
  queue.Push(0);
  index_t tv = 0;
  while (!queue.IsEmpty()) {
    TCAtom *a = queue.Pop();
    if (a == 0) {
      if (queue.IsEmpty()) {
        break;
      }
      tv++;
      queue.Push(0);
      continue;
    }
    if (a->GetTag() != -1) {
      continue;
    }
    a->SetTag(tv);
    for (size_t i=0; i < a->AttachedSiteCount(); i++) {
      TCAtom::Site &st = a->GetAttachedSite(i);
      if (!st.atom->IsAvailable()) {
        continue;
      }
      if (st.atom->GetTag() == -1) {
        queue.Push(st.atom);
      }
    }
  }
  for (size_t i=0; i < r.atoms.Count(); i++) {
    for (size_t j=0; j < r.atoms[i]->AttachedSiteCount(); j++) {
      TCAtom &a = r.atoms[i]->GetAttachedAtom(j);
      if (!a.IsAvailable()) {
        continue;
      }
      if (a.GetTag() == 1 && a.GetType().z > 1) {
        ring::substituent &s = r.substituents.Add(
          new ring::substituent(r, *r.atoms[i]));
        s.atoms.Add(a);
        trace_substituent(s);
      }
      else if (a.GetTag() == -2) { // straight to the ring
        r.substituents.Add(
          new ring::substituent(r, *r.atoms[i])).ring_count++;
      }
    }
  }
  // build the substituent trees
  for (size_t i=0; i < r.substituents.Count(); i++) {
    ring::substituent &s = r.substituents[i];
    trace_tree(s.atoms, s.tree);
  }
}
//.............................................................................
fragments::tree_node &fragments::fragment::trace_tree(TCAtomPList &atoms,
  tree_node &tree)
{
  if (atoms.Count() == 1) {
    tree.trunk.Add(atoms[0]);
    return tree;
  }
  QuickSorter::Sort(atoms, ring::substituent::atom_cmp());
  trace_branch(atoms.GetLast(), tree);
  tree.trunk.ForEach(ACollectionItem::TagSetter(0));
  TPtrList<tree_node> branches;
  branches.Add(tree);
  for (size_t i=atoms.Count()-2; i != InvalidIndex; i--) {
    if (!atoms[i]->IsProcessed()) {
      tree_node &b = *(new tree_node);
      TCAtom *ta = trace_branch(atoms[i], b);
      const index_t t = ta->GetTag();
      if ((size_t)t >= branches.Count()) {
        delete &b;
        throw TFunctionFailedException(__OlxSourceInfo, "trace tree");
      }
      b.trunk.ForEach(ACollectionItem::TagSetter(branches.Count()));
      branches[t]->branches.Add(b);
      branches.Add(b);
      ta->SetTag(t); //restore the tag to the original branch
    }
  }
  tree.sort();
  return tree;
}
//.............................................................................
ConstPtrList<TCAtom> fragments::fragment::trace_ring_d(TCAtom &ra) {
  TCAtomPList ring;
  TCAtom *a = &ra;
  ring.Add(a);
  index_t trim_tag = -1;
  while (a != 0) {
    bool added = false;
    TCAtom *b = a;
    size_t ring_c = ring.Count();
    for (size_t i = 0; i < b->AttachedSiteCount(); i++) {
      TCAtom &aa = b->GetAttachedAtom(i);
      if (!aa.IsAvailable()) {
        continue;
      }
      if (aa.GetTag() == b->GetTag() - 1) {
        a = ring.Add(aa);
        added = true;
      }
      if (ring_c > 2 && &aa == ring[0]) {
        trim_tag = b->GetTag() - 1;
        a = 0;
        break;
      }
    }
    if (!added && trim_tag == -1) {
      ring.Clear();
      break;
      //throw TFunctionFailedException(__OlxSourceInfo, "assert");
    }
  }
  // trim
  while (!ring.IsEmpty() &&
    ring.GetLast()->GetTag() == trim_tag)
  {
    ring.SetCount(ring.Count() - 1);
  }
  return ring;
}
//.............................................................................
TTypeList<TCAtomPList>::const_list_type fragments::fragment::trace_ring_b(
  TQueue<TCAtom*> &queue, TCAtomPList &ring, bool flag) const
{
  TTypeList<TCAtomPList> rv;
  typedef TQueue<TCAtom *> queue_t;
  atoms_.ForEach(
    TCAtom::FlagSetter(catom_flag_Processed, false));
  ring.ForEach(
    TCAtom::FlagSetter(catom_flag_Processed, true));

  TCAtom *la = 0;
  while (!queue.IsEmpty()) {
    TCAtom *a = queue.Pop();
    TCAtomPList to_queue;
    bool stop = false;
    for (size_t i = 0; i < a->AttachedSiteCount(); i++) {
      TCAtom::Site &st = a->GetAttachedSite(i);
      if (!st.atom->IsAvailable()) {
        continue;
      }
      if (st.atom->GetTag() < a->GetTag()) {
        if (st.atom->IsProcessed()) {
          la = st.atom;
        }
        else {
          to_queue << st.atom;
        }
      }
      else if (st.atom->GetTag() == a->GetTag()) {
        if (st.atom->IsProcessed() && ring.Count() > 3) {
          stop = true;
        }
      }
    }
    if (stop) {
      break;
    }
    if (to_queue.Count() > 2) {
      for (size_t i = 0; i < to_queue.Count(); i++) {
        for (size_t j = i+1; j < to_queue.Count(); j++) {
          queue_t q(queue);
          TCAtomPList &r = rv.AddCopy(ring);
          q.Push(r.Add(to_queue[i]));
          q.Push(r.Add(to_queue[j]));
          TTypeList<TCAtomPList> nrings = trace_ring_b(q, r);
          if (r.IsEmpty()) {
            rv.Delete(rv.Count()-1);
          }
          for (size_t k = 0; k < nrings.Count(); k++) {
            rv.Add(nrings[k]);
          }
          nrings.ReleaseAll();
        }
      }
      ring.Clear();
      return rv;
    }
    else {
      if (!flag && to_queue.Count() > 1 && la == 0) {
        for (size_t i = 0; i < to_queue.Count(); i++) {
          queue_t q(queue);
          TCAtomPList &r = rv.AddCopy(ring);
          q.Push(r.Add(to_queue[i]));
          TTypeList<TCAtomPList> nrings = trace_ring_b(q, r);
          if (r.IsEmpty()) {
            rv.Delete(rv.Count()-1);
          }
          for (size_t k = 0; k < nrings.Count(); k++) {
            rv.Add(nrings[k]);
          }
          nrings.ReleaseAll();
        }
        ring.Clear();
        return rv;
      }
      for (size_t i = 0; i < to_queue.Count(); i++) {
        queue.Push(ring.Add(to_queue[i]))->SetProcessed(true);
      }
    }
    if (la != 0) {
      break;
    }
  }
  // trim
  if (la != 0) {
    while (ring.Count() > 0 &&
      ring[ring.Count()-1]->GetTag() <= la->GetTag())
    {
      ring[ring.Count()-1]->SetProcessed(false);
      ring.SetCount(ring.Count()-1);
    }
    ring.Add(la)->SetProcessed(true);
  }
  return rv;
}
//.............................................................................
TTypeList<TCAtomPList>::const_list_type fragments::fragment::trace_ring_b(
  TCAtom &a) const
{
  TTypeList<TCAtomPList> rings;
  TCAtomPList &ring = rings.AddNew();
  TQueue<TCAtom*> queue;
  queue.Push(ring.Add(a));
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    TCAtom::Site &st = a.GetAttachedSite(i);
    if (!st.atom->IsAvailable()) {
      continue;
    }
    if (st.atom->GetTag() == a.GetTag()) {
      queue.Push(ring.Add(st.atom));
    }
  }
  TTypeList<TCAtomPList> nrings = trace_ring_b(queue, ring, true);
  if (ring.IsEmpty()) {
    rings.Delete(rings.Count()-1);
  }
  for (size_t i = 0; i < nrings.Count(); i++) {
    rings.Add(nrings[i]);
  }
  nrings.ReleaseAll();
  return rings;
}
//.............................................................................
void fragments::fragment::trace_substituent(ring::substituent &s) const {
  atoms_.ForEach(
    TCAtom::FlagSetter(catom_flag_Processed, false));
  s.parent.atoms.ForEach(
    TCAtom::FlagSetter(catom_flag_Processed, true));
  for (size_t i=1; i < s.atoms.Count(); i++) { // hidden recursion
    if (s.atoms[i]->IsProcessed()) {
      continue;
    }
    for (size_t j=0; j < s.atoms[i]->AttachedSiteCount(); j++) {
      TCAtom &a = s.atoms[i]->GetAttachedAtom(j);
      if (a.IsProcessed() || !a.IsAvailable()) {
        continue;
      }
      if (a.GetTag() <= s.atoms[i]->GetTag()) {
        if (a.GetTag() == -2) {
          s.ring_count++;
        }
        continue;
      }
      s.atoms.Add(a);
    }
  }
}
//.............................................................................
TCAtom *fragments::fragment::trace_branch(TCAtom *a, tree_node &b) {
  while (true) {
    if (b.trunk.Count() > 1 && b.trunk.GetLast() == a) {
      throw TFunctionFailedException(__OlxSourceInfo, "internal error");
    }
    b.trunk.Add(a);
    for (size_t i=0; i < a->AttachedSiteCount(); i++) {
      TCAtom &st = a->GetAttachedAtom(i);
      if (!st.IsAvailable()) {
        continue;
      }
      if (st.IsProcessed() || st.GetTag() == 0) {
        b.trunk.Add(st);
        b.trunk.ForEach(TCAtom::FlagSetter(catom_flag_Processed, true));
        return &st;
      }
      if (st.GetTag() < a->GetTag() && st.GetTag() > 0) {
        a = &st;
        break;
      }
    }
  }
}
//.............................................................................
fragments::tree_node fragments::fragment::build_tree() {
  tree_node b;
  return trace_tree(atoms_, b);
}
//.............................................................................
uint64_t fragments::fragment::calc_node_hash(
  TEGraphNode<uint64_t, TCAtom *> &nd) const
{
  mask_neighbours(-1, -2);
  TQueue<TCAtom *> aqueue;
  aqueue.Push(nd.GetObject());
  aqueue.Push(0);
  index_t v = 0;
  TArrayList<size_t> counts(16, olx_list_init::zero());
  while (!aqueue.IsEmpty()) {
    TCAtom *n = aqueue.Pop();
    if (n == 0) {
      if (aqueue.IsEmpty()) {
        break;
      }
      v++;
      aqueue.Push(0);
      continue;
    }
    if (n->GetTag() != -1) {
      continue;
    }
    n->SetTag(v);
    if (counts.Count() <= (size_t)v) {
      counts.SetCount(v + 1, olx_list_init::zero());
    }
    counts[v] += (size_t)n->GetType().z;
    for (size_t i = 0; i < n->AttachedSiteCount(); i++) {
      TCAtom &aa = n->GetAttachedAtom(i);
      if (aa.GetTag() == -1 && aa.IsAvailable()) {
        aqueue.Push(&aa);
      }
    }
  }
  uint64_t rv = ((uint64_t)nd.GetObject()->GetType().z) << 56;
  rv |= ((uint64_t)v) << 48;
  int64_t h = 0;
  for (size_t i = counts.Count(); i != 0; i--) {
    h = (h << 4) | counts[i - 1];
  }
  rv |= (h & 0x0000ffffffffffffULL);
  return rv;
}
//.............................................................................
uint64_t fragments::fragment::mix_node_hash(
  TEGraphNode<uint64_t, TCAtom *>& node,
  const olxdict<TCAtom*, TEGraphNode<uint64_t, TCAtom *>*,
  TPointerComparator>& map)
{
  TArrayList<uint64_t> ids(node.Count());
  for (size_t i = 0; i < node.Count(); i++) {
    ids[i] = map.Get(node[i].GetObject())->GetData();
  }
  BubbleSorter::Sort(ids, TPrimitiveComparator());
  uint64_t id = 0;
  for (size_t i = 0; i < ids.Count(); i++) {
    if ((id & 1) == 1) {
      id |= (ids[i] << 16);
    }
    else {
      id ^= (ids[i] >> 16);
    }
  }
  uint64_t rv = (node.GetData() & 0xffff000000000000ULL);
  rv |= (id & 0x0000ffffffffffffULL);
  return rv;
}
//.............................................................................
olx_object_ptr<TEGraphNode<uint64_t, TCAtom *> >
fragments::fragment::build_graph() const
{
  typedef TEGraphNode<uint64_t, TCAtom *> node_t;
  // mask out atoms of this fragment
  mask_neighbours(atoms_, -1, -2);
  olx_object_ptr<node_t> root(new node_t(0, atoms_[0]));
  TQueue<TCAtom *> aqueue;
  aqueue.Push(root->GetObject());
  aqueue.Push(0);
  index_t v = 0;
  while (!aqueue.IsEmpty()) {
    TCAtom *n = aqueue.Pop();
    if (n == 0) {
      if (aqueue.IsEmpty()) {
        break;
      }
      v++;
      aqueue.Push(0);
      continue;
    }
    if (n->GetTag() != -1) {
      continue;
    }
    n->SetTag(v);
    for (size_t i = 0; i < n->AttachedSiteCount(); i++) {
      TCAtom &aa = n->GetAttachedAtom(i);
      if (aa.GetTag() == -1 && aa.IsAvailable()) {
        aqueue.Push(&aa);
      }
    }
  }
  TQueue<node_t*> queue;
  queue.Push(&root);
  olxdict<TCAtom*, node_t*, TPointerComparator> map;
  map.Add(root->GetObject(), &root);
  while (!queue.IsEmpty()) {
    node_t *n = queue.Pop();
    for (size_t i = 0; i < n->GetObject()->AttachedSiteCount(); i++) {
      TCAtom &aa = n->GetObject()->GetAttachedAtom(i);
      if (aa.GetTag() < 0 || !aa.IsAvailable()) {
        continue;
      }
      if (aa.GetTag() > n->GetObject()->GetTag()) {
        map.Add(&aa, queue.Push(&n->NewNode(0, &aa)));
      }
    }
  }
  calc_hashes(root);
  olxdict<node_t *, uint64_t, TPointerComparator> h2s;
  mix_hashes(root, map, h2s);
  assign_hashes(root, h2s);
  root->SetRoot(true);
  return root;
}
//.............................................................................
bool fragments::fragment::does_match(TCAtom &a, TCAtom &b, TCAtomPList &p) {
  if (a.GetType() != b.GetType() || a.IsRingAtom() != b.IsRingAtom() ||
    get_neighbour_count(a) != get_neighbour_count(b))
  {
    return false;
  }
  a.SetTag(4);
  b.SetTag(3);
  TEBitArray used(b.AttachedSiteCount());
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    TCAtom &aa = a.GetAttachedAtom(i);
    if (aa.GetTag() != 2 || !aa.IsAvailable()) {
      continue;
    }
    bool matched = false;
    for (size_t j = 0; j < b.AttachedSiteCount(); j++) {
      TCAtom &ba = b.GetAttachedAtom(j);
      if (ba.GetTag() > 1 || ba.GetType() != aa.GetType() || used[j] || !ba.IsAvailable()) {
        continue;
      }
      if (does_match(aa, ba, p)) {
        matched = true;
        used.SetTrue(j);
        break;
      }
    }
    if (!matched) {
      a.SetTag(2);
      b.SetTag(0);
      return false;
    }
  }
  p.Add(b);
  return true;
}
//.............................................................................
TCAtomPList::const_list_type fragments::fragment::get_matching_set(
  TCAtom &root, const fragments::fragment &f)
{
  TCAtomPList rv;
  does_match(f[0], root, rv);
  if (rv.Count() != f.count()) {
    rv.Clear();
  }
  return rv;
}
//.............................................................................
ConstTypeList<fragments::ring> fragments::fragment::get_rings(
  const TCAtomPList &r_atoms) const
{
  TTypeList<fragments::ring> rv;
  if (r_atoms.IsEmpty()) {
    return rv;
  }
  for (size_t i = 0; i < r_atoms.Count(); i++) {
    TTypeList<TCAtomPList> nrings = trace_ring_b(*r_atoms[i]);
    for (size_t j = 0; j < nrings.Count(); j++) {
      if (nrings[j].Count() > 2) {
        rv.AddNew(nrings[j]);
      }
    }
  }
  atoms_.ForEach(TCAtom::FlagSetter(catom_flag_Processed, false));
  // sort the ring according to the connectivity
  for (size_t i=0; i < rv.Count(); i++) {
    if (!rv[i].atoms.IsEmpty()) {
      // need for the case of overlapping rings
      rv[i].atoms.ForEach(TCAtom::FlagSetter(catom_flag_Processed, true));
      try {
        rv[i] = ring_sorter(rv[i].atoms);
        if (rv[i].atoms.IsEmpty()) {
          rv.NullItem(i);
        }
      }
      catch (const TExceptionBase &e) {
        rv.NullItem(i);
      }
    }
  }
  rv.Pack();
  return rv;
}
//.............................................................................
ConstPtrList<TCAtom> fragments::fragment::ring_sorter(const TCAtomPList &r) {
  if (r.Count() < 3) {
    return new TCAtomPList(r);
  }
  TCAtomPList res(r.Count());
  res.Set(0, r[0])->SetProcessed(false);
  for (size_t i=0; i < r.Count()-1; i++) {
    bool set=false;
    for (size_t j=0; j < res[i]->AttachedSiteCount(); j++) {
      TCAtom &a = res[i]->GetAttachedAtom(j);
      if (a.IsProcessed()) {
        res.Set(i+1, a)->SetProcessed(false);
        set = true;
        break;
      }
    }
    if (!set) {
      return new TCAtomPList(r);
    }
  }
  return res;
}
//.............................................................................
//.............................................................................
void fragments::expand_node(TCAtom &a, TCAtomPList &atoms) {
  atoms.Add(a)->SetTag(1);
  for (size_t i=0; i < a.AttachedSiteCount(); i++) {
    TCAtom &aa = a.GetAttachedAtom(i);
    if (!aa.IsAvailable() || aa.GetTag() != 0) {
      continue;
    }
    expand_node(aa, atoms);
  }
}
//.............................................................................
ConstTypeList<fragments::fragment> fragments::extract(TAsymmUnit &au) {
  TTypeList<fragments::fragment> rv;
  TCAtomPList &atoms = au.GetAtoms();
  atoms.ForEach(ACollectionItem::TagSetter(0));
  size_t cnt = 0;
  for (size_t i=0; i < atoms.Count(); i++) {
    if (!atoms[i]->IsAvailable()) {
      continue;
    }
    if (atoms[i]->GetTag() == 0) {
      TCAtomPList catoms;
      expand_node(*atoms[i], catoms);
      rv.AddNew().set_atoms(catoms);
      if ((cnt += catoms.Count()) == atoms.Count()) {
        break;
      }
    }
  }
  return rv;
}
//.............................................................................
struct CAtomGraphAnalyser  {
  TEGraphNode<uint64_t, TCAtom *> &RootA, &RootB;
  size_t CallsCount;
  bool Invert;
  double permutations;
  time_t start_time;
  struct TagSetter {
    size_t calls;
    TagSetter() : calls(0) {}
    bool OnItem(const TEGraphNode<uint64_t, TCAtom *> &v) {
      calls++;
      v.GetObject()->SetTag(1);
      return true;
    }
  };
  CAtomGraphAnalyser(TEGraphNode<uint64_t, TCAtom *> &rootA,
    TEGraphNode<uint64_t, TCAtom *> &rootB)
    : RootA(rootA), RootB(rootB), CallsCount(0), Invert(false)
  {}

  static TArrayList<align::pair>& AtomsToPairs(
    const TTypeList<olx_pair_t<TCAtom*, TCAtom*> >& atoms,
    TArrayList<align::pair>& pairs,
    bool invert)
  {
    if (atoms.IsEmpty()) return pairs;
    pairs.SetCount(atoms.Count());
    const TAsymmUnit& au1 = *atoms[0].GetA()->GetParent();
    const TAsymmUnit& au2 = *atoms[0].GetB()->GetParent();
    for (size_t i = 0; i < atoms.Count(); i++) {
      vec3d v1 = atoms[i].GetA()->ccrd(),
        v2 = atoms[i].GetB()->ccrd();
      if (invert)  v2 *= -1;
      pairs[i].a.value = au1.CellToCartesian(v1);
      pairs[i].a.weight = 1;
      pairs[i].b.value = au2.CellToCartesian(v2);
      pairs[i].b.weight = 1;
    }
    return pairs;
  }
  //..............................................................................
  static align::out GetAlignmentInfo(
    const TTypeList<olx_pair_t<TCAtom*, TCAtom*> > &atoms,
    bool invert)
  {
    TArrayList<align::pair> pairs;
    return align::FindAlignmentQuaternions(AtomsToPairs(atoms,
      pairs, invert));
  }

  static TTypeList< olx_pair_t<TCAtom *, TCAtom *> >::const_list_type
    CollectResult(TEGraphNode<uint64_t, TCAtom*> &a,
    TEGraphNode<uint64_t, TCAtom*> &b)
  {
    TTypeList< olx_pair_t<TCAtom *, TCAtom *> > rv;
    TagSetter tag_s;
    a.Traverser.Traverse(a, tag_s);
    rv.SetCapacity(tag_s.calls);
    b.Traverser.Traverse(b, tag_s);
    CollectResult(a, b, rv);
     return rv;
  }

  static void CollectResult(
    TEGraphNode<uint64_t, TCAtom*> &subRoot,
    TEGraphNode<uint64_t, TCAtom*> &Root,
    TTypeList< olx_pair_t<TCAtom *, TCAtom *> > &res)
  {
    if (!subRoot.ShallowEquals(Root))  return;
    res.AddNew(subRoot.GetObject(), Root.GetObject());
    subRoot.GetObject()->SetTag(0);
    Root.GetObject()->SetTag(0);
    for (size_t i = 0; i < subRoot.Count(); i++) {
      if (subRoot[i].GetObject()->GetTag() != 0 &&
        Root[i].GetObject()->GetTag() != 0)
      {
        CollectResult(subRoot[i], Root[i], res);
      }
    }
  }

  void OnStart(double perms) {
    permutations = perms;
    start_time = TETime::msNow();
  }

  double CalcRMS() {
    TTypeList< olx_pair_t<TCAtom*, TCAtom*> > matchedAtoms;
    TagSetter tag_s;
    RootA.Traverser.Traverse(RootA, tag_s);
    matchedAtoms.SetCapacity(tag_s.calls);
    RootB.Traverser.Traverse(RootB, tag_s);
    CollectResult(RootA, RootB, matchedAtoms);
    matchedAtoms.Pack();
    CallsCount++;
    align::out ao = GetAlignmentInfo(matchedAtoms, Invert);
    return ao.rmsd[0];
  }

  double CalcRMS(const TEGraphNode<uint64_t, TCAtom *> &src,
    const TEGraphNode<uint64_t, TCAtom *> &dest)
  {
    if ((TETime::msNow() - start_time) >= 60000) {
      throw TFunctionFailedException(__OlxSourceInfo,
        olxstr("the procedure has been terminated. Number of permutations: ") <<
        permutations << ", number of calls: " << CallsCount
        );
    }
    return CalcRMS();
  }

  void OnFinish() {}
};

ConstTypeList<fragments::fragment> fragments::extract(const TCAtomPList &aua,
  const fragment &f_, const olx_pset<int>* parts)
{
  if (f_.is_disjoint()) {
    throw TInvalidArgumentException(__OlxSourceInfo,
      "set of atoms is disconnected");
  }

  TEBitArray arr(aua.Count());
  // mark ring atoms
  {
    fragment x(aua);
    for (size_t i = 0; i < aua.Count(); i++) {
      TCAtom &a = *aua[i];
      if (a.IsAvailable() && (a.GetType().z < 0 ||
        (parts != 0 && !parts->Contains(a.GetPart()))))
      {
        a.SetDeleted(true);
        arr.SetTrue(i);
      }
      a.SetTag(-1);
    }
    
    for (size_t i=0; i < aua.Count(); i++) {
      if (aua[i]->IsAvailable() && aua[i]->GetTag() == -1) {
        TCAtomPList r_atoms;
        x.breadth_first_tags(i, &r_atoms);
        for (size_t j = 0; j < r_atoms.Count(); j++) {
          TTypeList<TCAtomPList> rings = x.trace_ring_b(*r_atoms[j]);
          for (size_t k = 0; k < rings.Count(); k++) {
            rings[k].ForEach(TCAtom::FlagSetter(catom_flag_RingAtom, true));
          }
        }
      }
    }
    //for (size_t i = 0; i < aua.Count(); i++) {
    //  aua[i]->SetLabel(aua[i]->GetTag(), false);
    //  if (aua[i]->IsRingAtom()) {
    //    aua[i]->SetLabel(aua[i]->GetLabel() + 'r', false);
    //  }
    //}
  }
  fragment f = f_;
  fragment::order_list(f.atoms());
  f.mask_neighbours(2, 1);
  const size_t bc = fragment::get_neighbour_count(f[0], 2);
  olx_object_ptr<fragment::node_t> fr = f.build_graph();
  aua.ForEach(ACollectionItem::TagSetter(0));
  TCAtomPList of_interest;
  for (size_t i = 0; i < aua.Count(); i++) {
    TCAtom &a = *aua[i];
    if (!a.IsAvailable() || a.GetType() != f[0].GetType() ||
      fragment::get_neighbour_count(a, 0) < bc)
    {
      continue;
    }
    of_interest.Add(a);
  }
  TTypeList<TCAtomPList> matching;
  for (size_t i = 0; i < of_interest.Count(); i++) {
    aua.ForEach(ACollectionItem::TagSetter(0));
    f.mask_neighbours(2, 1);
    for (size_t j = 0; j < matching.Count(); j++) {
      matching[j].ForEach(ACollectionItem::TagSetter(4));
    }
    if (of_interest[i]->GetTag() != 0) {
      continue;
    }
    TCAtomPList &matching_set = matching.Add(
      fragment::get_matching_set(*of_interest[i], f).Release());
    if (!matching_set.IsEmpty()) {
      olx_reverse(matching_set);
      fragment f1(matching_set);
      olx_object_ptr<fragment::node_t> fr1 = f1.build_graph();
      CAtomGraphAnalyser ga(fr, fr1);
      ga.Invert = false;
      if (!fr1->FullMatchEx(fr, ga)) { // should not happen
        matching.Delete(matching.Count() - 1);
      }
      else {
        TTypeList<olx_pair_t<TCAtom *, TCAtom *> > m =
          ga.CollectResult(fr, fr1);
        if (m.Count() != f_.count()) {
          throw TFunctionFailedException(__OlxSourceInfo, "assert");
        }
        f_.atoms().ForEach(ACollectionItem::IndexTagSetter());
        for (size_t j = 0; j < m.Count(); j++) {
          matching_set[m[j].a->GetTag()] = m[j].b;
        }
      }
    }
    else {
      matching.Delete(matching.Count() - 1);
    }
  }
  TTypeList<fragments::fragment> rv;
  for (size_t i = 0; i < matching.Count(); i++) {
    rv.Add(new fragment(matching[i]));
  }

  for (size_t i = 0; i < arr.Count(); i++) {
    if (arr[i]) {
      aua[i]->SetDeleted(false);
    }
  }
  return rv;
}
//.............................................................................
//.............................................................................
//.............................................................................
Framework::Framework(const fragments::fragment& frag,
  const olx_pset<index_t>& nodes)
{
  if (!frag.is_polymeric() || frag.count() == 0 || nodes.IsEmpty()) {
    return;
  }
  atoms.AddAll(frag.atoms());
  conn_info.SetCount(nodes.Count());
  vertex_map.SetCapacity(nodes.Count());
  // build vertices
  for (size_t i = 0; i < nodes.Count(); i++) {
    Vertex& v = vertices.AddNew(i);
    for (size_t j = 0; j < frag.count(); j++) {
      if (frag[j].GetTag() == nodes[i]) {
        v.atoms.Add(frag[j]);
      }
    }
    v.SetTag(nodes[i]);
    vertex_map.Add(nodes[i], &v);
  }
  for (size_t i = 0; i < nodes.Count(); i++) {
    for (size_t j = 0; j < frag.count(); j++) {
      if (!nodes.Contains(frag[j].GetTag())) {
        frag[i].SetTag(-1);
      }
    }
    set_tags(vertices[i]);

  }
}
//.............................................................................
void Framework::set_tags_(Framework::Vertex& v,
  TCAtom &a, const smatd &m,
  TTypeList<conn_atom_t>& dest)
{
  a.SetTag(1);
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    const TCAtom::Site& s = a.GetAttachedSite(i);
    if ((!m.IsFirst() && !s.matrix.IsFirst()) || !s.atom->IsAvailable()) {
      continue;
    }
    smatd rm = m.IsFirst() ? s.matrix : m;
    if (s.atom->GetTag() > 1 && s.atom->GetTag() != v.GetTag()) {
      bool uniq = true;
      for (size_t l = 0; l < dest.Count(); l++) {
        if (dest[l].a->GetTag() == s.atom->GetTag() && dest[l].b == rm) {
          uniq = false;
          break;
        }
      }
      if (uniq) {
        dest.Add(new conn_atom_t(vertex_map.Get(s.atom->GetTag()), rm, m.IsFirst() || rm.IsI()));
      }
      continue;
    }
    if (s.atom->GetTag() == -1) {
      set_tags_(v, *s.atom, rm, dest);
    }
  }
}
//.............................................................................
void Framework::set_tags(Framework::Vertex& v) {
  for (size_t vai = 0; vai < v.atoms.Count(); vai++) {
    TCAtom& a = *v.atoms[vai];
    for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
      const TCAtom::Site& s = a.GetAttachedSite(i);
      if (s.atom->GetTag() != -1) {
        // directly bound
        if (s.atom->GetTag() != v.GetTag()) {

        }
        continue;
      }
      TTypeList<conn_atom_t>& dest = conn_info[v.id];
      size_t d = dest.Count();
      set_tags_(v, *s.atom, s.matrix, dest);
      Linker* linker = 0;
      for (size_t i = 0; i < atoms.Count(); i++) {
        if (atoms[i]->GetTag() == 1) {
          if (linker == 0) {
            size_t id = vertices.Count();
            linker = &linkers.AddNew();
          }
          linker->atoms.Add(atoms[i]);
        }
      }
      if (linker != 0) {
        linker->vertices << &v;
      }
      for (size_t j = d; j < dest.Count(); j++) {
        if (linker != 0) {
          linker->vertices << dest[j].a;
        }
        TTypeList<conn_atom_t>& dest_j = conn_info[dest[j].a->id];
        for (size_t k = j + 1; k < dest.Count(); k++) {
          smatd rm = dest[j].b.GetInverse() * dest[k].b;
          bool uniq = true;
          for (size_t l = 0; l < dest_j.Count(); l++) {
            if (dest_j[l].a == dest[k].a && dest_j[l].b == rm) {
              uniq = false;
              break;
            }
          }
          if (uniq) {
            dest_j.AddNew(dest[k].a, rm, s.matrix.IsFirst() || rm.IsI());
          }
          // check reverse link
          uniq = true;
          rm = dest[k].b.GetInverse() * dest[j].b;
          TTypeList<conn_atom_t>& dest_k = conn_info[dest[k].a->id];
          for (size_t l = 0; l < dest_k.Count(); l++) {
            if (dest_k[l].a == dest[j].a && dest_k[l].b == rm) {
              uniq = false;
              break;
            }
          }
          if (uniq) {
            dest_k.AddNew(dest[j].a, rm, s.matrix.IsFirst() || rm.IsI());
          }
        }
      }
    }
  }
}
//.............................................................................
void Framework::describe() const {
  for (size_t i = 0; i < linkers.Count(); i++) {
    TBasicApp::NewLogEntry() << alg::label(linkers[i].atoms, " ");

  }
}
//.............................................................................
//.............................................................................
//.............................................................................
NetTools::NetTools(fragments::fragment& frag, const TCAtomPList& nodes_, bool verbose)
  : verbose(verbose), nodes(nodes_)
{
  if (!frag.is_polymeric() || frag.count() == 0 || nodes_.IsEmpty()) {
    return;
  }
  conn_map.SetCapacity(nodes.Count());
  for (size_t i = 0; i < nodes.Count(); i++) {
    conn_map.Add(nodes[i]->GetId(), i);
  }
  conn_info.SetCount(nodes.Count());
  for (size_t i = 0; i < nodes.Count(); i++) {
    frag.atoms().ForEach(ACollectionItem::TagSetter(-1));
    set_tags(*nodes[i]);
  }
}
//.............................................................................
TTypeList<TTypeList<NetTools::atom_t> >::const_list_type NetTools::extract_triangles() {
  TTypeList<TTypeList<NetTools::atom_t> > rv;
  if (nodes.IsEmpty()) {
    return rv;
  }
  vec3d_list fitted_centres;
  const TAsymmUnit& au = *nodes[0]->GetParent();
  for (size_t i = 0; i < conn_info.Count(); i++) {
    TTypeList<olx_pair_t<vec3d, size_t> > centres;
    if (verbose) {
      TBasicApp::NewLogEntry() << "From " << nodes[i]->GetLabel();
    }
    vec3d centre = au.Orthogonalise(nodes[i]->ccrd());
    vec3d_list vertices;
    for (size_t j = 0; j < conn_info[i].Count(); j++) {
      vec3d c = au.Orthogonalise(conn_info[i][j].b * conn_info[i][j].a->ccrd());
      if (verbose) {
        TBasicApp::NewLogEntry() << " to " << conn_info[i][j].a->GetLabel() <<
          ": " << centre.DistanceTo(c)
          << " (" << TSymmParser::MatrixToSymm(conn_info[i][j].b) << ")" << " "
          << conn_info[i][j].c;
        vertices << c;
      }
      if (conn_info[i][j].c) {
        centres.AddNew(c, j);
      }
    }
    if (verbose && vertices.Count() == 4) {
      TBasicApp::NewLogEntry() << "Volume around " << nodes[i]->GetLabel()
        << ": " << olxstr::FormatFloat(2,
          olx_tetrahedron_volume(vertices[0],
            vertices[1], vertices[2], vertices[3]));
    }
    if (centres.Count() >= 2) {
      for (size_t i1 = 0; i1 < centres.Count(); i1++) {
        for (size_t i2 = i1 + 1; i2 < centres.Count(); i2++) {
          const TTypeList<conn_atom_t>& con1 =
            conn_info[conn_map[conn_info[i][centres[i1].b].a->GetId()]];
          bool connected = false;
          smatd rm = conn_info[i][centres[i1].b].b.GetInverse()
            * conn_info[i][centres[i2].b].b;
          for (size_t c = 0; c < con1.Count(); c++) {
            if (con1[c].a->GetId() == conn_info[i][centres[i2].b].a->GetId() &&
              con1[c].b == rm)
            {
              connected = true;
              break;
            }
          }
          if (!connected) {
            if (verbose) {
              TBasicApp::NewLogEntry() << conn_info[i][centres[i1].b].a->GetLabel()
                << " is not connected to " << conn_info[i][centres[i2].b].a->GetLabel()
                << " (" << TSymmParser::MatrixToSymm(rm) << ")";
            }
            continue;
          }
          vec3d c = (centre + centres[i1].a + centres[i2].a) / 3;
          bool uniq = true;
          for (size_t ci = 0; ci < fitted_centres.Count(); ci++) {
            if (fitted_centres[ci].QDistanceTo(c) < 1e-4) {
              uniq = false;
              break;
            }
          }
          if (uniq) {
            fitted_centres << c;
            TTypeList<NetTools::atom_t>& r = rv.AddNew();
            r.AddNew(nodes[i], centre);
            r.AddNew(conn_info[i][centres[i1].b].a, centres[i1].a);
            r.AddNew(conn_info[i][centres[i2].b].a, centres[i2].a);
          }
        }
      }
    }
  }
  return rv;
}
//.............................................................................
void NetTools::set_tags_(TCAtom& a, const smatd& m,
  TTypeList<conn_atom_t>& dest)
{
  a.SetTag(1);
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    const TCAtom::Site& s = a.GetAttachedSite(i);
    if (s.atom->GetTag() != -1 ||
      (!m.IsFirst() && !s.matrix.IsFirst()))
    {
      continue;
    }
    smatd rm = m.IsFirst() ? s.matrix : m;
    if (conn_map.HasKey(s.atom->GetId())) {
      bool uniq = true;
      for (size_t l = 0; l < dest.Count(); l++) {
        if (dest[l].a == s.atom && dest[l].b == rm) {
          uniq = false;
          break;
        }
      }
      if (uniq) {
        dest.Add(new conn_atom_t(s.atom, rm, m.IsFirst() || rm.IsI()));
      }
      continue;
    }
    if (s.atom->GetTag() == -1) {
      set_tags_(*s.atom, rm, dest);
    }
  }
}
//.............................................................................
void NetTools::set_tags(TCAtom& a) {
  a.SetTag(1);
  for (size_t i = 0; i < a.AttachedSiteCount(); i++) {
    const TCAtom::Site& s = a.GetAttachedSite(i);
    /* //     enable this for just 'real' ligands
    if (!s.matrix.IsFirst()) {
      continue;
    }
    */
    if (s.atom->GetTag() != -1) {
      continue;
    }
    TTypeList<conn_atom_t>& dest = conn_info[conn_map[a.GetId()]];
    size_t d = dest.Count();
    set_tags_(*s.atom, s.matrix, dest);
    for (size_t j = d; j < dest.Count(); j++) {
      TTypeList<conn_atom_t>& dest_j = conn_info[conn_map[dest[j].a->GetId()]];
      for (size_t k = j + 1; k < dest.Count(); k++) {
        smatd rm = dest[j].b.GetInverse() * dest[k].b;
        bool uniq = true;
        for (size_t l = 0; l < dest_j.Count(); l++) {
          if (dest_j[l].a == dest[k].a && dest_j[l].b == rm) {
            uniq = false;
            break;
          }
        }
        if (uniq) {
          dest_j.AddNew(dest[k].a, rm, s.matrix.IsFirst() || rm.IsI());
        }
        // check reverse link
        uniq = true;
        rm = dest[k].b.GetInverse() * dest[j].b;
        TTypeList<conn_atom_t>& dest_k = conn_info[conn_map[dest[k].a->GetId()]];
        for (size_t l = 0; l < dest_k.Count(); l++) {
          if (dest_k[l].a == dest[j].a && dest_k[l].b == rm) {
            uniq = false;
            break;
          }
        }
        if (uniq) {
          dest_k.AddNew(dest[j].a, rm, s.matrix.IsFirst() || rm.IsI());
        }
      }
    }
  }
}
//.............................................................................
//.............................................................................
//.............................................................................
bool Analysis::trim_18(TAsymmUnit &au) {
  size_t mult = (au.MatrixCount()+1)*
    TCLattice::GetLattMultiplier(au.GetLatt());
  double mn = (double)au.CalcCellVolume()/(mult*18);
  TCAtomPList atoms;
  double ac = 0, qac = 0;
  for (size_t i = 0; i < au.AtomCount(); i++) {
    TCAtom &a = au.GetAtom(i);
    if (a.GetType().z < 2 || a.IsDeleted()) {
      if (a.GetType().z == -1) {
        qac += 1./ a.GetDegeneracy();
      }
      continue;
    }
    atoms.Add(a);
    ac += 1./a.GetDegeneracy();
  }
  if ((ac + qac) <= mn) {
    return false;
  }
  TCAtomPList peaks = peaks::extract(au);
  peaks::proximity_clean(peaks);
  TTypeList<peaks::range> peak_ranges = peaks::analyse(
    peaks::extract(au));
  if (mn > ac) {
    double s_oc = 0;
    size_t i = peak_ranges.Count();
    while (--i !=InvalidIndex && mn > s_oc) {
      if (peak_ranges[i].get_mean() < 1.5 && s_oc > 0.75*mn) {
        break;
      }
      atoms.AddAll(peak_ranges[i].peaks);
      for (size_t j = 0; j < peak_ranges[i].peaks.Count(); j++) {
        s_oc += 1./peak_ranges[i].peaks[j]->GetDegeneracy();
      }
    }
    for (; i != InvalidIndex; i--) {
      peak_ranges[i].delete_all();
    }
  }
  else {
    size_t p_i = peak_ranges.Count();
    while (--p_i !=InvalidIndex) {
      if (peak_ranges[p_i].get_mean() > 2) {
        atoms.AddAll(peak_ranges[p_i].peaks);
      }
      else {
        break;
      }
    }
    for (; p_i != InvalidIndex; p_i--) {
      peak_ranges[p_i].delete_all();
    }
  }
  ac = 0;
  for (size_t i = 0; i < atoms.Count(); i++) {
    if (ac > mn*1.25) {
      atoms[i]->SetDeleted(true);
    }
    else {
      ac += 1./atoms[i]->GetDegeneracy();
    }
  }
  return true;
}
//.............................................................................
double Analysis::find_scale(TLattice &latt) {
  ConstTypeList<TAutoDB::TAnalysisResult> ares =
    TAutoDB::GetInstance().AnalyseStructure(latt);
  double res = 0, wght = 0;;
  for (size_t i=0; i < ares.Count(); i++)  {
    if (ares[i].atom->GetType() == iQPeakZ) {
      TTypeList<TAutoDB::Type> hits;
      if(!ares[i].list3.IsEmpty())
        hits = ares[i].list3;
      else if(!ares[i].list2.IsEmpty())
        hits = ares[i].list2;
      else  {
        hits = ares[i].list1;
        hits.AddCopyAll(ares[i].enforced);
      }
      size_t m = olx_min(2, hits.Count());
      for (size_t j=0; j < m; j++) {
        res += hits[j].type.z*hits[j].fom/ares[i].atom->GetQPeak();
        wght += hits[j].fom;
      }
    }
  }
  if (wght!=0)
    res /= wght;
  return res;
}
//.............................................................................
bool Analysis::analyse_u_eq(TAsymmUnit &au) {
  TTypeList<fragments::fragment> frags =
    fragments::extract(au);
  for (size_t i=0; i < frags.Count(); i++) {
    TBasicApp::NewLogEntry() << frags[i].get_mean_u_eq();
  }
  return false;
}
//.............................................................................
const cm_Element &Analysis::check_proposed_element(
  TCAtom &a, const cm_Element &e, ElementPList *set)
{
  if (!alg::check_connectivity(a, e) || !alg::check_geometry(a, e)) {
    return a.GetType();
  }
  if (XElementLib::IsGroup8(e)) {
    cm_Element *pe = XElementLib::FindByZ(e.z - 1);
    if (pe != 0) {
      return *pe;
    }
  }
  return e;
}
//.............................................................................
const cm_Element &Analysis::check_atom_type(TSAtom &a) {
  static sorted::ObjectPrimitive<short> types;
  if (types.IsEmpty()) {
    types.Add(iCarbonZ);
    types.Add(iOxygenZ);
    types.Add(iFluorineZ);
    types.Add(iChlorineZ);
    types.Add(iSulphurZ);
    types.Add(33); // arsenic
    types.Add(iBromineZ);
  }
  if (types.IndexOf(a.GetType().z) == InvalidIndex) {
    return a.GetType();
  }

  TUnitCell &uc = a.CAtom().GetParent()->GetLattice().GetUnitCell();
  TAtomEnvi ae = uc.GetAtomEnviList(a);
  size_t metal_c = 0;
  for (size_t i = 0; i < ae.Count(); i++) {
    if (XElementLib::IsMetal(ae.GetCAtom(i).GetType())) {
      metal_c++;
    }
  }
  size_t non_metal_c = ae.Count() - metal_c;
  if (a.GetType() == iOxygenZ) {
    if (non_metal_c > 2) {
      return XElementLib::GetByIndex(iNitrogenIndex);
    }
  }
  else if (a.GetType() == iFluorineZ) {
    if (non_metal_c > 2) {
      return XElementLib::GetByIndex(iNitrogenIndex);
    }
    if (non_metal_c > 1) {
      return XElementLib::GetByIndex(iOxygenIndex);
    }
  }
  else if (a.GetType() == iChlorineZ) {
    if (non_metal_c <= 1) return a.GetType();
    if (metal_c != 0) {
      if (ae.Count() == 4) {// PR3->M
        return XElementLib::GetByIndex(iPhosphorusIndex);
      }
      if (ae.Count() > 2) { //SR2->M
        return XElementLib::GetByIndex(iSulphurIndex);
      }
    }
    if (ae.Count() == 3) { // PR3
      return XElementLib::GetByIndex(iPhosphorusIndex);
    }
    return XElementLib::GetByIndex(iSulphurIndex);
  }
  else if (a.GetType() == 33) { // arsenic
    if (non_metal_c <= 1) {
      return *XElementLib::FindByZ(iBromineZ);
    }
  }
  else if (a.GetType() == iSulphurZ) {
    if (non_metal_c <= 1) {
      return XElementLib::GetByIndex(iChlorineIndex);
    }
    else if (ae.Count() > 6) { // reset - bad conenctivity
      return XElementLib::GetByIndex(iCarbonIndex);
    }
  }
  else if (a.GetType() == iBromineZ) {
    if (non_metal_c > 1) {
      return *XElementLib::FindByZ(33);
    }
  }
  else if (a.GetType() == iCarbonZ) {
    if (ae.Count() == 0) {
      return XElementLib::GetByIndex(iOxygenIndex);
    }
  }
  return a.GetType();
}
//.............................................................................
void Analysis::funFindScale(const TStrObjList& Params, TMacroData& E) {
  bool apply = Params.IsEmpty() ? false : Params[0].ToBool();
  TLattice &latt = TXApp::GetInstance().XFile().GetLattice();
  double scale = find_scale(latt);
  if (scale > 0) {
    for (size_t i = 0; i < latt.GetObjects().atoms.Count(); i++) {
      TSAtom &a = latt.GetObjects().atoms[i];
      if (a.GetType() == iQPeakZ && apply) {
        int z = olx_round(a.CAtom().GetQPeak()*scale);
        const cm_Element *tp = XElementLib::FindByZ(z),
          *tp1 = NULL;
        // find previous halogen vs noble gas or alkaline metal
        if (tp != NULL) {
          if (XElementLib::IsGroup8(*tp) ||
            XElementLib::IsGroup1(*tp) ||
            XElementLib::IsGroup2(*tp))
          {
            tp1 = XElementLib::PrevGroup(7, tp);
          }
          a.CAtom().SetType(tp1 == NULL ? *tp : *tp1);
        }
      }
    }
  }
  E.SetRetVal(scale);
}
//.............................................................................

TLibrary *Analysis::ExportLibrary(const olxstr& name) {
  TLibrary* lib = new TLibrary(name);
  lib->Register(
    new TStaticFunction(&Analysis::funTrim, "Trim", fpNone | fpOne,
    "Trims the size of the asymmetric unit according to the 18 A^3 rule. "
    "Returns true if any atoms were deleted")
    );
  lib->Register(
    new TStaticFunction(&Analysis::funFindScale, "Scale", fpNone | fpOne,
    "Scales the Q-peaks according to found fragments. "
    "Returns the scale or 0")
    );
  lib->Register(
    new TStaticFunction(&Analysis::funAnaluseUeq, "AnalyseUeq", fpNone | fpOne,
    "Prints the mean Ueq for each fragment. Always returns false")
    );
  return lib;
}
