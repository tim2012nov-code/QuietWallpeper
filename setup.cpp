#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <zlib.h>
#include <algorithm>
#include <string>
#include <vector>
using std::min; using std::max;
#include <gdiplus.h>
using std::wstring; using namespace Gdiplus;
#define KEY L"Software\\TihieOboi"
#define RUN L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define UNI L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\QuietWall"
static int cLang,gHover,gDown,gState; static bool gRemove,gDesk=true,gAuto=true,gRun=true,gWipe=false; static float K=1; static Bitmap* gBg;
static void Box(std::vector<DWORD>& p,int w,int h,int r,bool vert){
  std::vector<DWORD> src=p;int n=vert?h:w,lines=vert?w:h;
  for(int l=0;l<lines;l++){
    auto at=[&](int i){i=i<0?0:i>=n?n-1:i;return vert?i*w+l:l*w+i;};
    int s[3]={0,0,0};
    for(int i=-r;i<=r;i++){DWORD c=src[at(i)];for(int k=0;k<3;k++)s[k]+=(c>>(8*k))&255;}
    for(int i=0;i<n;i++){
      DWORD o=0xFF000000;for(int k=0;k<3;k++)o|=(DWORD)(s[k]/(2*r+1))<<(8*k);p[at(i)]=o;
      DWORD a=src[at(i+r+1)],b=src[at(i-r)];for(int k=0;k<3;k++)s[k]+=(int)((a>>(8*k))&255)-(int)((b>>(8*k))&255);
    }
  }
}
static void Round(GraphicsPath& p,RectF r,float a){float d=a*2;
  p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.GetRight()-d,r.Y,d,d,270,90);p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);p.AddArc(r.X,r.GetBottom()-d,d,d,90,90);p.CloseFigure();}
static bool gFlat;static float gTop=0,gBot=1e9f;
static bool gLive;static float gK=1;
struct Shape;static void AddShape(float,float,float,float,float,float,float,float);
static void Glass(Graphics& g,RectF r,float rad,int alpha){
  GraphicsPath p;Round(p,r,rad);
  if(gFlat){SolidBrush b(alpha>=45?Color(255,62,62,68):Color(255,40,40,44));g.FillPath(&b,&p);return;}
  if(gLive){AddShape(r.X*gK,r.Y*gK,r.Width*gK,r.Height*gK,rad*gK,min(alpha,90)/900.f,max(0.f,gTop)*gK,min(gBot,100000.f)*gK);return;}
  SolidBrush b(Color(min(alpha+8,120),255,255,255));g.FillPath(&b,&p);
}
static void Text(Graphics& g,const wstring& s,RectF r,float size,StringAlignment a=StringAlignmentNear,bool bold=false,int alpha=255){
  FontFamily fam(cLang==3?L"Microsoft YaHei UI":L"Segoe UI"),spare(L"Tahoma");
  Font f(fam.IsAvailable()?&fam:&spare,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
  StringFormat sf;sf.SetAlignment(a);sf.SetLineAlignment(StringAlignmentCenter);sf.SetFormatFlags(StringFormatFlagsNoWrap);sf.SetTrimming(StringTrimmingEllipsisCharacter);
  if(!gFlat){SolidBrush sh(Color(150,0,0,0));g.DrawString(s.c_str(),-1,&f,RectF(r.X+1,r.Y+1,r.Width,r.Height),&sf,&sh);}
  SolidBrush br(Color(alpha,255,255,255));g.DrawString(s.c_str(),-1,&f,r,&sf,&br);
}

#include "common.h"
static const wchar_t* TR[][4]={
{L"Установка QuietWall",L"Install QuietWall",L"Встановлення QuietWall",L"安装 QuietWall"},{L"Удаление QuietWall",L"Uninstall QuietWall",L"Видалення QuietWall",L"卸载 QuietWall"},
{L"Ярлык на рабочем столе",L"Desktop shortcut",L"Ярлик на робочому столі",L"桌面快捷方式"},{L"Запуск с Windows",L"Start with Windows",L"Запуск з Windows",L"开机启动"},
{L"Запустить после установки",L"Run after install",L"Запустити після встановлення",L"安装后运行"},{L"Удалить и мои обои",L"Also delete my wallpapers",L"Видалити і мої шпалери",L"同时删除我的壁纸"},
{L"Установить",L"Install",L"Встановити",L"安装"},{L"Удалить",L"Uninstall",L"Видалити",L"卸载"},{L"Подождите…",L"Please wait…",L"Зачекайте…",L"请稍候…"},
{L"Готово",L"Done",L"Готово",L"完成"},{L"Ошибка: не удалось записать файлы",L"Error: could not write files",L"Помилка: не вдалося записати файли",L"错误：无法写入文件"},{L"Закрыть",L"Close",L"Закрити",L"关闭"}};
static const wchar_t* T(int i){return TR[i][cLang];}
static wstring SysDir(int id){wchar_t p[MAX_PATH]=L"";SHGetFolderPathW(0,id,0,0,p);return p;}
static wstring Dir(){return SysDir(CSIDL_LOCAL_APPDATA)+L"\\Programs\\QuietWall";}
static wstring Link(int id){return SysDir(id)+L"\\QuietWall.lnk";}
static void Str(const wchar_t* key,const wchar_t* n,const wstring& v){RegSetKeyValueW(HKEY_CURRENT_USER,key,n,REG_SZ,v.c_str(),(v.size()+1)*2);}
static void Num(const wchar_t* key,const wchar_t* n,DWORD v){RegSetKeyValueW(HKEY_CURRENT_USER,key,n,REG_DWORD,&v,4);}
static void CloseApp(){
  HWND w=FindWindowW(L"TOctl",0);if(!w)return;DWORD pid;GetWindowThreadProcessId(w,&pid);
  HANDLE p=OpenProcess(PROCESS_TERMINATE|SYNCHRONIZE,FALSE,pid);if(p){TerminateProcess(p,0);WaitForSingleObject(p,4000);CloseHandle(p);}Sleep(700);
}
// ресурс: 4 байта исходного размера + zlib
static bool Extract(int id,const wstring& to){
  HRSRC r=FindResourceW(0,MAKEINTRESOURCEW(id),(LPCWSTR)RT_RCDATA);if(!r)return false;
  const BYTE* d=(const BYTE*)LockResource(LoadResource(0,r));DWORD n=SizeofResource(0,r);
  uLongf size=*(const DWORD*)d;std::vector<BYTE> out(size);
  if(uncompress(out.data(),&size,d+4,n-4)!=Z_OK)return false;
  HANDLE f=INVALID_HANDLE_VALUE;for(int i=0;i<20&&f==INVALID_HANDLE_VALUE;i++){f=CreateFileW(to.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)Sleep(300);}
  if(f==INVALID_HANDLE_VALUE)return false;
  DWORD w=0;bool ok=WriteFile(f,out.data(),size,&w,0)&&w==size;CloseHandle(f);return ok;
}
static void Shortcut(const wstring& lnk){
  if(GetFileAttributesW(lnk.c_str())!=INVALID_FILE_ATTRIBUTES)return;
  IShellLinkW* s;if(FAILED(CoCreateInstance(CLSID_ShellLink,0,CLSCTX_INPROC_SERVER,IID_IShellLinkW,(void**)&s)))return;
  s->SetPath((Dir()+L"\\QuietWall.exe").c_str());s->SetWorkingDirectory(Dir().c_str());
  IPersistFile* f;if(SUCCEEDED(s->QueryInterface(IID_IPersistFile,(void**)&f))){f->Save(lnk.c_str(),TRUE);f->Release();}s->Release();
}
// переносит обои из прежней портативной папки (по записи автозапуска)
static void Migrate(){
  wchar_t v[600];DWORD z=sizeof(v);if(RegGetValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi",RRF_RT_REG_SZ,0,v,&z))return;
  wstring s=v;if(s.empty()||s[0]!=L'"')return;s=s.substr(1,s.find(L'"',1)-1);
  wstring from=s.substr(0,s.find_last_of(L'\\'))+L"\\wallpapers\\",to=Dir()+L"\\wallpapers\\";
  WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW((from+L"*").c_str(),&d);if(h==INVALID_HANDLE_VALUE)return;
  do if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))CopyFileW((from+d.cFileName).c_str(),(to+d.cFileName).c_str(),TRUE);while(FindNextFileW(h,&d));FindClose(h);
}
static bool Install(){
  CloseApp();wstring d=Dir();
  SHCreateDirectoryExW(0,(d+L"\\mpv").c_str(),0);CreateDirectoryW((d+L"\\wallpapers").c_str(),0);
  if(!Extract(10,d+L"\\QuietWall.exe")||!Extract(11,d+L"\\mpv\\mpv.exe")||!Extract(12,d+L"\\mpv\\vulkan-1.dll")||!Extract(13,d+L"\\uninstall.exe")||!Extract(14,d+L"\\autocrop.lua"))return false;
  Migrate();
  Num(KEY,L"Lang",cLang);Num(KEY,L"Init",1);
  if(gAuto)Str(RUN,L"TihieOboi",L"\""+d+L"\\QuietWall.exe\" --tray");else RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi");
  Shortcut(Link(CSIDL_PROGRAMS));if(gDesk)Shortcut(Link(CSIDL_DESKTOPDIRECTORY));
  Str(UNI,L"DisplayName",L"QuietWall");Str(UNI,L"DisplayVersion",VER);Str(UNI,L"DisplayIcon",d+L"\\QuietWall.exe");Str(UNI,L"UninstallString",L"\""+d+L"\\uninstall.exe\"");Str(UNI,L"InstallLocation",d);
  return true;
}
static void Uninstall(){
  CloseApp();wstring d=Dir();
  {wchar_t w[1024]=L"",st[8]=L"",ti[8]=L"";DWORD a=sizeof(w),b=sizeof(st),c=sizeof(ti);
   if(!RegGetValueW(HKEY_CURRENT_USER,KEY,L"OldStyle",RRF_RT_REG_SZ,0,st,&b)){
     RegGetValueW(HKEY_CURRENT_USER,KEY,L"OldWall",RRF_RT_REG_SZ,0,w,&a);RegGetValueW(HKEY_CURRENT_USER,KEY,L"OldTile",RRF_RT_REG_SZ,0,ti,&c);
     DeskSet(w,st,ti);DeleteFileW((Data()+L"still.bmp").c_str());}}
  RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi");RegDeleteKeyW(HKEY_CURRENT_USER,UNI);RegDeleteKeyW(HKEY_CURRENT_USER,KEY);
  DeleteFileW(Link(CSIDL_PROGRAMS).c_str());DeleteFileW(Link(CSIDL_DESKTOPDIRECTORY).c_str());
  DeleteFileW((d+L"\\QuietWall.exe").c_str());DeleteFileW((d+L"\\autocrop.lua").c_str());DeleteFileW((d+L"\\sound.log").c_str());DeleteFileW((d+L"\\mpv\\mpv.exe").c_str());DeleteFileW((d+L"\\mpv\\vulkan-1.dll").c_str());RemoveDirectoryW((d+L"\\mpv").c_str());
  if(gWipe){wstring l=d+L"\\wallpapers\\";WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((l+L"*").c_str(),&f);
    if(h!=INVALID_HANDLE_VALUE){do if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))DeleteFileW((l+f.cFileName).c_str());while(FindNextFileW(h,&f));FindClose(h);}
    RemoveDirectoryW(l.c_str());}
}
// uninstall.exe удаляет себя после закрытия
static void SelfDelete(){
  wstring d=Dir(),c=L"cmd.exe /c ping -n 3 127.0.0.1 >nul & del /q \""+d+L"\\uninstall.exe\" & rmdir \""+d+L"\"";
  STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi;
  if(CreateProcessW(0,&c[0],0,0,FALSE,CREATE_NO_WINDOW,0,SysDir(CSIDL_LOCAL_APPDATA).c_str(),&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
}
struct Hit{RectF r;int id;};static std::vector<Hit> gHits;
static void Button(Graphics& g,int id,RectF r,const wstring& s,bool accent){
  Glass(g,r,r.Height/2,gHover==id?70:30);
  if(accent){GraphicsPath p;Round(p,r,r.Height/2);SolidBrush b(Color(gHover==id?200:160,30,130,255));g.FillPath(&b,&p);}
  Text(g,s,r,15,StringAlignmentCenter);gHits.push_back({r,id});
}
static void Draw(Graphics& g){
  gHits.clear();g.Clear(Color(0,0,0,0));{GraphicsPath p;Round(p,RectF(0,0,520,420),22);if(gLive)AddShape(0,0,520*gK,420*gK,22*gK,0,0,100000);else{SolidBrush b(gFlat?Color(255,24,24,27):Color(160,14,16,22));g.FillPath(&b,&p);}}
  Text(g,T(gRemove?1:0),RectF(28,18,400,36),20,StringAlignmentNear,true);
  Button(g,2,RectF(476,20,28,28),L"×",false);
  if(!gRemove){const wchar_t* l[]={L"RU",L"EN",L"UA",L"中文"};
    for(int i=0;i<4;i++)Button(g,10+i,RectF(28+i*66.f,66,58,30),l[i],cLang==i);}
  Glass(g,RectF(20,110,480,214),22,18);
  if(gState==0){
    int n=gRemove?1:3;
    for(int i=0;i<n;i++){bool on=gRemove?gWipe:i==0?gDesk:i==1?gAuto:gRun;RectF r(34,124+i*64.f,452,56);
      Glass(g,r,16,gHover==20+i?60:20);Text(g,T(gRemove?5:2+i),RectF(52,r.Y,340,r.Height),15);
      RectF sw(418,r.Y+15,52,26);GraphicsPath p;Round(p,sw,13);SolidBrush b(on?Color(230,30,130,255):Color(90,0,0,0));g.FillPath(&b,&p);
      SolidBrush knob(Color(255,255,255,255));g.FillEllipse(&knob,sw.X+(on?29.f:3.f),sw.Y+3,20.f,20.f);gHits.push_back({r,20+i});}
    Button(g,1,RectF(130,344,260,50),T(gRemove?7:6),true);
  }else{
    Text(g,T(gState==1?8:gState==2?9:10),RectF(28,110,464,214),18,StringAlignmentCenter);
    if(gState>1)Button(g,2,RectF(130,344,260,50),T(11),true);
  }
}
#include "layer.h"
static void AddShape(float x,float y,float w,float h,float r,float a,float t,float b){gShapes.push_back({x,y,w,h,r,a,t,b});}
static void Act(HWND h,int id){
  if(id==2){DestroyWindow(h);return;}
  if(id>=10&&id<14)cLang=id-10;
  if(id==20){if(gRemove)gWipe=!gWipe;else gDesk=!gDesk;}
  if(id==21)gAuto=!gAuto;if(id==22)gRun=!gRun;
  if(id==1&&gState==0){gState=1;Present(h,K,Draw);
    if(gRemove){Uninstall();gState=2;}
    else{gState=Install()?2:3;
      if(gState==2&&gRun){AllowSetForegroundWindow(ASFW_ANY);ShellExecuteW(0,L"open",(Dir()+L"\\QuietWall.exe").c_str(),0,Dir().c_str(),SW_SHOWNORMAL);DestroyWindow(h);return;}}}
  Present(h,K,Draw);
}
static int At(LPARAM l){PointF p(GET_X_LPARAM(l)/K,GET_Y_LPARAM(l)/K);for(auto& v:gHits)if(v.r.Contains(p))return v.id;return 0;}
static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
  case WM_PAINT:ValidateRect(h,0);Present(h,K,Draw);return 0;
  case WM_TIMER:GpuTick();return 0;
  case WM_MOVE:for(auto& g:gWins)if(g.h==h)GpuRender(g);return 0;
  case WM_ERASEBKGND:return 1;
  case WM_NCHITTEST:{POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);for(auto& v:gHits)if(v.r.Contains(PointF(p.x/K,p.y/K)))return HTCLIENT;return HTCAPTION;}
  case WM_MOUSEMOVE:{int i=At(l);if(i!=gHover){gHover=i;Present(h,K,Draw);}return 0;}
  case WM_LBUTTONDOWN:gDown=At(l);return 0;
  case WM_LBUTTONUP:{int i=At(l),d=gDown;gDown=0;if(i&&i==d)Act(h,i);return 0;}
  case WM_DESTROY:PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR cmd,int){
  SetProcessDPIAware();CoInitializeEx(0,COINIT_APARTMENTTHREADED);
  GdiplusStartupInput in;ULONG_PTR token;GdiplusStartup(&token,&in,0);
  gRemove=!FindResourceW(0,MAKEINTRESOURCEW(10),(LPCWSTR)RT_RCDATA);
  WORD ui=PRIMARYLANGID(GetUserDefaultUILanguage());cLang=ui==LANG_RUSSIAN?0:ui==LANG_UKRAINIAN?2:ui==LANG_CHINESE?3:1;
  DWORD v,z=4;if(!RegGetValueW(HKEY_CURRENT_USER,KEY,L"Lang",RRF_RT_REG_DWORD,0,&v,&z))cLang=v%4;
  {DWORD f,n=4;gFlat=!RegGetValueW(HKEY_CURRENT_USER,KEY,L"Low",RRF_RT_REG_DWORD,0,&f,&n)&&f;}
  if(strstr(cmd,"/silent")&&!gRemove){
    gDesk=false;gAuto=RegGetValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi",RRF_RT_REG_SZ,0,0,0)==ERROR_SUCCESS;
    Install();ShellExecuteW(0,L"open",(Dir()+L"\\QuietWall.exe").c_str(),L"--tray",Dir().c_str(),SW_SHOWNORMAL);return 0;}
  HDC sc=GetDC(0);K=GetDeviceCaps(sc,LOGPIXELSX)/96.f;ReleaseDC(0,sc);
  // фон: цветные пятна под сильным размытием
  {const int w=130,h=105;gBg=new Bitmap(w,h,PixelFormat32bppARGB);{Graphics g(gBg);g.Clear(Color(255,24,34,84));
     SolidBrush a(Color(255,40,150,220)),b(Color(255,170,60,170)),c(Color(255,30,200,170));g.FillEllipse(&a,-20,-20,80,70);g.FillEllipse(&b,70,40,90,80);g.FillEllipse(&c,10,75,55,50);}
   BitmapData d;Rect r(0,0,w,h);gBg->LockBits(&r,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&d);
   std::vector<DWORD> p((DWORD*)d.Scan0,(DWORD*)d.Scan0+w*h);for(int i=0;i<2;i++){Box(p,w,h,3,false);Box(p,w,h,3,true);}
   std::copy(p.begin(),p.end(),(DWORD*)d.Scan0);gBg->UnlockBits(&d);}
  if(!GpuInit())gGpu=false;
  WNDCLASSW wc={};wc.lpfnWndProc=Proc;wc.hInstance=hi;wc.lpszClassName=L"QWsetup";wc.hCursor=LoadCursorW(0,IDC_ARROW);wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(2));RegisterClassW(&wc);
  int W=(int)(520*K),H=(int)(420*K);
  HWND h=CreateWindowExW(WS_EX_APPWINDOW|GlassStyle(),L"QWsetup",L"QuietWall Setup",WS_POPUP|WS_MINIMIZEBOX,(GetSystemMetrics(SM_CXSCREEN)-W)/2,(GetSystemMetrics(SM_CYSCREEN)-H)/2,W,H,0,0,hi,0);
  GlassAttach(0,h);ShowWindow(h,SW_SHOW);Present(h,K,Draw);SetTimer(h,1,16,0);
  MSG msg;while(GetMessageW(&msg,0,0,0)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(gRemove&&gState==2)SelfDelete();
  return 0;
}
