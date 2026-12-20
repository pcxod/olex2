/******************************************************************************
* Copyright (c) 2004-2011 O. Dolomanov, OlexSys                               *
*                                                                             *
* This file is part of the OlexSys Development Framework.                     *
*                                                                             *
* This source file is distributed under the terms of the licence located in   *
* the root folder.                                                            *
******************************************************************************/

#include "btnext.h"
#include "frameext.h"
#include "olxstate.h"
#include "fsext.h"
#include "olxvar.h"
#include "edict.h"
#include <wx/mstream.h>

using namespace ctrl_ext;
//..............................................................................
void AButtonBase::SetActionQueue(TActionQueue& q, const olxstr& dependMode) {
  ActionQueue = &q;
  DependMode = dependMode;
  ActionQueue->Add(this);
}
//..............................................................................
bool AButtonBase::Execute(const IOlxObject *Sender, const IOlxObject *Data,
  TActionQueue *)
{
  if (Data && Data->Is<TModeChange>()) {
    const TModeChange* mc = (const TModeChange*)Data;
    SetDown(TModeRegistry::CheckMode(DependMode));
  }
  return true;
}
//..............................................................................
void AButtonBase::SetDown(bool v) {
  if (Down == v) {
    return;
  }
  if (Down) {
    Down = false;
    OnUp.Execute((AOlxCtrl*)this);
  }
  else {
    Down = true;
    OnDown.Execute((AOlxCtrl*)this);
  }
}
//..............................................................................
void AButtonBase::_ClickEvent() {
  if (Down) {
    OnUp.Execute((AOlxCtrl*)this);
  }
  OnClick.Execute((AOlxCtrl*)this);
  if (!Down) {
    OnDown.Execute((AOlxCtrl*)this);
  }
  Down = !Down;
}
//..............................................................................
//..............................................................................
//..............................................................................
TButton::TButton(wxWindow* parent, wxWindowID id, const wxString& label,
  const wxPoint& pos, const wxSize& size, long style)
: wxButton(parent, id, label, pos, size, style),
  AButtonBase(this)
{
  Bind(wxEVT_BUTTON, &TButton::ClickEvent, this);
  Bind(wxEVT_ENTER_WINDOW, &TButton::MouseEnterEvent, this);
  Bind(wxEVT_LEAVE_WINDOW, &TButton::MouseLeaveEvent, this);
  Bind(wxEVT_PAINT, &TButton::PaintEvent, this);
}
//..............................................................................
void TButton::ClickEvent(wxCommandEvent&) {
  AButtonBase::_ClickEvent();
  SetFocus();
}
//..............................................................................
void TButton::MouseEnterEvent(wxMouseEvent& event) {
  SetCursor(wxCursor(wxCURSOR_HAND));
  if (!GetHint().IsEmpty()) {
    SetToolTip(GetHint().u_str());
  }
  event.Skip();
}
//..............................................................................
void TButton::MouseLeaveEvent(wxMouseEvent& event) {
  event.Skip();
}
//..............................................................................
void TButton::PaintEvent(wxPaintEvent& evt) {
  if (IsBeingDeleted() || drawParams.IsEmpty()) {
    evt.Skip();
#ifdef __MAC__
    wxPaintDC dc(this);
    dc.SetBrush(wxBrush(GetBackgroundColour(), wxBRUSHSTYLE_SOLID));
    dc.SetTextForeground(GetForegroundColour());
    wxSize sz = dc.GetTextExtent(GetLabel());
    dc.DrawText(GetLabel(), (WI.GetWidth() - sz.GetWidth()) / 2,
      (WI.GetHeight() - sz.GetHeight()) / 2);
    evt.Skip(false);
#endif
    return;
  }
  wxPaintDC dc(this);
  wxColor bg = GetBackgroundColour();
  int border_width = drawParams.Find("border.width", "1").ToInt();
  bool in_wnd = GetScreenRect().Contains(wxGetMousePosition());
  if (in_wnd) {
    int alpha1 = drawParams.Find("highlight.lightness",
      CustomDraw_Highlight_Lightness).ToInt();
    bg = GetBackgroundColour().ChangeLightness(alpha1);
  }
  dc.SetBrush(wxBrush(bg, wxBRUSHSTYLE_SOLID));
  if (border_width > 0) {
    int alpha = drawParams.Find("border.lightness",
      CustomDraw_Border_Lightness).ToInt();
    double border_r = drawParams.Find("border.radius", "0").ToDouble();
    dc.SetPen(wxPen(GetBackgroundColour().ChangeLightness(alpha), 1, wxPENSTYLE_SOLID));
    if (border_r > 0) {
      dc.DrawRoundedRectangle(0, 0, WI.GetWidth(), WI.GetHeight(), border_r);
    }
    else {
      dc.DrawRectangle(0, 0, WI.GetWidth(), WI.GetHeight());
    }
  }
  wxSize sz = dc.GetTextExtent(GetLabel());
  dc.DrawText(GetLabel(), (WI.GetWidth() - sz.GetWidth()) / 2,
    (WI.GetHeight()-sz.GetHeight())/2);
  evt.Skip(false);
}
//..............................................................................
//..............................................................................
//..............................................................................
TBmpButton::TBmpButton(wxWindow* parent, wxWindowID id, const wxBitmap& bitmap,
const wxPoint& pos, const wxSize& size, long style)
: wxBitmapButton(parent, id, bitmap, pos, size, style),
AButtonBase(this)
{
  Bind(wxEVT_BUTTON, &TBmpButton::ClickEvent, this);
  Bind(wxEVT_ENTER_WINDOW, &TBmpButton::MouseEnterEvent, this);
  Bind(wxEVT_LEAVE_WINDOW, &TBmpButton::MouseLeaveEvent, this);
}
//..............................................................................
void TBmpButton::MouseEnterEvent(wxMouseEvent& event)  {
  SetCursor(wxCursor(wxCURSOR_HAND));
  if (!GetHint().IsEmpty()) {
    SetToolTip(GetHint().u_str());
  }
  event.Skip();
}
//..............................................................................
void TBmpButton::MouseLeaveEvent(wxMouseEvent& event) {
  event.Skip();
}
//..............................................................................
//..............................................................................
//..............................................................................
#ifdef __GNUC__
const short TImgButton::stUp;
const short TImgButton::stDown;
const short TImgButton::stDisabled;
const short TImgButton::stHover;
#endif
//..............................................................................
TImgButton::TImgButton(wxWindow* parent)
  : wxPanel(parent), AButtonBase(this)
{
  Bind(wxEVT_LEFT_DOWN, &TImgButton::MouseDownEvent, this);
  Bind(wxEVT_LEFT_UP, &TImgButton::MouseUpEvent, this);
  Bind(wxEVT_MOTION, &TImgButton::MouseMoveEvent, this);
  Bind(wxEVT_ENTER_WINDOW, &TImgButton::MouseEnterEvent, this);
  Bind(wxEVT_LEAVE_WINDOW, &TImgButton::MouseLeaveEvent, this);
  Bind(wxEVT_PAINT, &TImgButton::PaintEvent, this);
  Bind(wxEVT_ERASE_BACKGROUND, &TImgButton::EraseBGEvent, this);
  state = 0;
  width = height = -1;
  ProcessingOnDown = MouseIn = false;
}
//..............................................................................
void TImgButton::MouseEnterEvent(wxMouseEvent& event) {
  SetCursor(wxCursor(wxCURSOR_HAND));
  if (!GetHint().IsEmpty()) {
    SetToolTip(GetHint().u_str());
  }
  MouseIn = true;
  if (state != stDisabled && state != stDown) {
    state = stHover;
    Paint();
  }
  event.Skip();
}
//..............................................................................
void TImgButton::MouseLeaveEvent(wxMouseEvent& event) {
  MouseIn = false;
  if (state != stDisabled && state != stUp && !ProcessingOnDown) {
    state = stUp;
    Paint();
  }
  event.Skip();
}
//..............................................................................
const wxBitmap& TImgButton::ChooseBitmap() const {
  switch (state) {
  case stUp:        return bmpUp;
  case stDown:      return bmpDown;
  case stDisabled:  return bmpDisabled;
  case stHover:     return (bmpHover.IsOk() ? bmpHover : bmpUp);
  default:          return bmpUp;
  }
}
//..............................................................................
void TImgButton::Render(wxDC& dc) const {
  const wxBitmap& bmp = ChooseBitmap();
  if (bmp.IsOk()) {
#ifdef __MAC__
    dc.DrawBitmap(bmp, 0, 0, true);
#else
    wxBitmap tbmp(bmp.GetWidth(), bmp.GetHeight(), bmp.GetDepth());
    wxMemoryDC mdc(tbmp);
    mdc.SetBackground(wxBrush(GetBackgroundColour()));
    mdc.Clear();
    mdc.DrawBitmap(bmp, 0, 0, true);
    dc.Blit(0, 0, bmp.GetWidth(), bmp.GetHeight(), &mdc, 0, 0, wxCOPY);
#endif
  }
}
//..............................................................................
void TImgButton::MouseDownEvent(wxMouseEvent& event) {
  if (state == stDisabled || state == stDown) {
    return;
  }
  state = stDown;
  Paint();
  ProcessingOnDown = true;
  OnDown.Execute(this);
  if (!MouseIn) {
    OnUp.Execute((AOlxCtrl*)this);
    state = stUp;
    Paint();
  }
  SetFocus();
  ProcessingOnDown = false;
}
//..............................................................................
void TImgButton::MouseUpEvent(wxMouseEvent& event) {
  if (state == stDisabled || state == stUp || state == stHover) {
    return;
  }
  OnUp.Execute(this);
  OnClick.Execute(this);
  state = stUp;
  Paint();
}
//..............................................................................
void TImgButton::MouseMoveEvent(wxMouseEvent& event) {
  if (state != stDisabled && state != stDown && state != stHover) {
    state = stHover;
    Paint();
  }
}
//..............................................................................
/* process-wide caches, so a page rebuild does not re-decode unchanged button
images. An image hit needs byte-identical file content, a bitmap is keyed by
the image data it was made from (pinned, so the pointer cannot be reused).
Wiped whole when full; never destroyed, wx objects must not outlive the GUI
*/
namespace {
  struct ImgCacheEntry { wxMemoryBuffer bytes; wxImage img; };
  struct BmpCacheEntry { wxImage pin; wxBitmap bmp; };
  struct ImgButtonCaches : public IOlxObject {
    olxstr_dict<ImgCacheEntry> img;
    olxstr_dict<BmpCacheEntry> bmp;
    static ImgButtonCaches*& instance() {
      static ImgButtonCaches* i = 0;
      return i;
    }
    ~ImgButtonCaches() { instance() = 0; }  // TEGC deleted us: forget the address
  };
  ImgButtonCaches& Caches() {
    ImgButtonCaches*& i = ImgButtonCaches::instance();
    if (i == 0) {
      i = &TEGC::AddP(new ImgButtonCaches);
    }
    return *i;
  }
  olxstr_dict<ImgCacheEntry>& ImgCache() { return Caches().img; }
  olxstr_dict<BmpCacheEntry>& BmpCache() { return Caches().bmp; }
}
//..............................................................................
wxBitmap TImgButton::BmpFromImage(const wxImage& img, int w, int h) const {
  const olxstr key = olxstr((size_t)img.GetRefData()) << ':' << w << 'x' << h;
  const size_t ci = BmpCache().IndexOf(key);
  if (ci != InvalidIndex) {
    return BmpCache().GetValue(ci).bmp;
  }
  if (BmpCache().Count() > 4096) {
    BmpCache().Clear();
  }
  BmpCacheEntry& e = BmpCache().Add(key);
  e.pin = img;
  if (img.GetWidth() != w || img.GetHeight() != h) {
    return (e.bmp = wxBitmap(img.Scale(w, h)));
  }
  return (e.bmp = wxBitmap(img));
}
//..............................................................................
void TImgButton::SetImages(const olxstr& src, int w, int h) {
  Source = src;
  width = w;
  height = h;
  const TStrList toks(src, ',');
  TTypeList<wxImage> images(4, false);
  short imgState = 0;
  for (size_t i = 0; i < toks.Count(); i++)  {
    const size_t ei = toks[i].IndexOf('=');
    if (ei == InvalidIndex) {
      continue;
    }
    const olxstr dest = toks[i].SubStringTo(ei),
      fn = toks[i].SubStringFrom(ei + 1);
    olx_object_ptr<wxFSFile> fsFile = TFileHandlerManager::GetFSFileHandler(fn);
    if (fsFile == 0) {
      TBasicApp::NewLogEntry(logError) << __OlxSrcInfo <<
        ": could not locate image '" << fn << '\'';
      continue;
    }
    wxMemoryOutputStream bytes;
    fsFile->GetStream()->Read(bytes);
    const void* data = bytes.GetOutputStreamBuffer()->GetBufferStart();
    const size_t len = bytes.GetLength();
    const size_t ci = ImgCache().IndexOf(fn);
    wxImage* img;
    if (ci != InvalidIndex && ImgCache().GetValue(ci).bytes.GetDataLen() == len &&
      memcmp(ImgCache().GetValue(ci).bytes.GetData(), data, len) == 0)
    {
      img = new wxImage(ImgCache().GetValue(ci).img);
    }
    else {
      wxLogNull bl;
      // old: decoded straight from the stream on every page build, no cache
      // img = new wxImage(*(fsFile->GetStream()), wxBITMAP_TYPE_ANY);
      wxMemoryInputStream mis(data, len);
      img = new wxImage(mis, wxBITMAP_TYPE_ANY);
      if (!img->IsOk()) {
        TBasicApp::NewLogEntry(logError) << "Failed to load image: " <<
          fn;
        delete img;
        continue;
      }
      if (ImgCache().Count() > 2048) {
        ImgCache().Clear();
      }
      ImgCacheEntry& e = ImgCache().Add(fn);
      e.bytes.SetDataLen(0);
      e.bytes.AppendData(data, len);
      e.img = *img;
    }
    if (dest.Equalsi("up")) {
      imgState |= TImgButton::stUp;
      images.Set(0, img);
    }
    else if (dest.Equalsi("down")) {
      imgState |= TImgButton::stDown;
      images.Set(1, img);
    }
    else if (dest.Equalsi("disabled")) {
      imgState |= TImgButton::stDisabled;
      images.Set(2, img);
    }
    else if (dest.Equalsi("hover")) {
      imgState |= TImgButton::stHover;
      images.Set(3, img);
    }
    else {
      delete img;
    }
  }
  images.Pack();
  SetImages(images, imgState, w, h);
}
//..............................................................................
void TImgButton::SetImages(const TTypeList<wxImage>& images, short imgState,
  int w, int h)
{
  if (images.IsEmpty()) {
    return;
  }
  if (w == -1) {
    w = images[0].GetWidth();
  }
  if (h == -1) {
    h = images[0].GetHeight();
  }
  wxPanel::SetSize(w, h);
  size_t img_index = 0;
  if ((imgState & stUp) != 0) {
    bmpUp = BmpFromImage(images[img_index++], w, h);
  }
  if (img_index < images.Count() && (imgState & stDown) != 0) {
    bmpDown = BmpFromImage(images[img_index++], w, h);
  }
  if (img_index < images.Count() && (imgState & stHover) != 0) {
    bmpHover = BmpFromImage(images[img_index++], w, h);
  }
  if (img_index < images.Count() && (imgState & stDisabled) != 0) {
    bmpDisabled = BmpFromImage(images[img_index++], w, h);
  }
}
//..............................................................................
void TImgButton::SetDown(bool v) {
  if (IsDown() != v) {
    olx_swap(bmpUp, bmpDown);
  }
  _SetDown(v);
}
//..............................................................................
void TImgButton::Reuse() {
  _SetDown(false);
  // SetImages sets only the bitmaps its source names
  bmpUp = bmpDown = bmpDisabled = bmpHover = wxNullBitmap;
  ResetActionQueues();
  if (ActionQueue != 0) {
    ActionQueue->Remove(this);
    ActionQueue = 0;
  }
  Data.SetLength(0);
  DependMode.SetLength(0);
  Hint.SetLength(0);
  UnsetToolTip();
  state = (MouseIn ? stHover : 0);
  ProcessingOnDown = false;
}
//..............................................................................
