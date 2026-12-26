#include "gpu.h"
static void Draw2D(Bitmap& buf,float k,void(*draw)(Graphics&)){
  Graphics g(&buf);g.ScaleTransform(k,k);g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);g.SetPixelOffsetMode(PixelOffsetModeHalf);draw(g);
}
// создать окно: для видеокарты без собственной поверхности, иначе прозрачный слой
static DWORD GlassStyle(){return gGpu?0x00200000 /*WS_EX_NOREDIRECTIONBITMAP*/:WS_EX_LAYERED;}
static void GlassAttach(int i,HWND h){
  if(!gGpu)return;
  // без исключения из захвата стекло снимало бы само себя
  if(!GpuAttach(gWins[i],h)){GpuLog("attach",0);if(gWins[i].sc){gWins[i].sc->Release();gWins[i].sc=0;}SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)|WS_EX_LAYERED);return;}
  if(!SetWindowDisplayAffinity(h,0x11))GpuLog("affinity",GetLastError());
}
static void Present(HWND h,float k,void(*draw)(Graphics&)){
  RECT rc;GetWindowRect(h,&rc);int w=rc.right-rc.left,ht=rc.bottom-rc.top;if(w<=0||ht<=0)return;
  GWin* gw=0;for(auto& g:gWins)if(gGpu&&g.h==h&&g.sc)gw=&g;
  gShapes.clear();gK=k;gLive=false;
  if(gw){
    if(gFlat)SetWindowDisplayAffinity(h,0);else gLive=SetWindowDisplayAffinity(h,0x11)!=0;
    std::vector<DWORD> px(w*ht,0);{Bitmap buf(w,ht,w*4,PixelFormat32bppPARGB,(BYTE*)px.data());Draw2D(buf,k,draw);}
    if(!GpuSize(*gw,w,ht))return;gw->shapes=gShapes;gCtx->UpdateSubresource(gw->ui.t,0,0,px.data(),w*4,0);GpuRender(*gw);return;
  }
  BITMAPINFO bi={{sizeof(BITMAPINFOHEADER),w,-ht,1,32,BI_RGB}};void* bits=0;
  HDC sc=GetDC(0),dc=CreateCompatibleDC(sc);HBITMAP b=CreateDIBSection(sc,&bi,DIB_RGB_COLORS,&bits,0,0);HGDIOBJ old=SelectObject(dc,b);
  {Bitmap buf(w,ht,w*4,PixelFormat32bppPARGB,(BYTE*)bits);Draw2D(buf,k,draw);}
  SIZE s={w,ht};POINT zero={0,0};BLENDFUNCTION f={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  UpdateLayeredWindow(h,sc,0,&s,dc,&zero,0,&f,ULW_ALPHA);
  SelectObject(dc,old);DeleteObject(b);DeleteDC(dc);ReleaseDC(0,sc);
}
