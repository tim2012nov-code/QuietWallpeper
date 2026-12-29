#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <objidl.h>
#include <algorithm>
#include <string>
#include <vector>
using std::min; using std::max;
#include <gdiplus.h>
using std::wstring; using namespace Gdiplus;
#define KEY L"Software\\TihieOboi"
#define RUN L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define PIPE L"\\\\.\\pipe\\quietwall"
#define TITLE L"QuietWall 12"
#define PIPE2 L"\\\\.\\pipe\\quietwall_music"
static const int WW=920,WH=600;
#include "common.h"

struct Item{wstring name;Bitmap* thumb;};
struct Hit{RectF r;int id;};
static HWND gMain,gMenu,gWall; static HANDLE gProc,gJob;
static std::vector<Item> gItems; static std::vector<Hit> gHits,gMenuHits;
static Bitmap* gBlur; static wstring gCur,gToast;
static bool gUser,gSentPause,gAuto,gCov=true,gSettings;
static Bitmap* gFrame;static int gIdx;static HANDLE gExt;static bool gSentMute,gMusMute;static int cUpd,gReveal;static int gDown,cFit,cCrop,cSnd,cVol=0;static HANDLE gMus;static bool gMusPause;
static int cLang,cDec,cApi,cFps,cLow,gHover,gMenuHover,gScroll,gAsk=-1; static float K=1;

static DWORD Get(const wchar_t* n,DWORD d){DWORD v,s=4;return RegGetValueW(HKEY_CURRENT_USER,KEY,n,RRF_RT_REG_DWORD,0,&v,&s)?d:v;}
static void Put(const wchar_t* n,DWORD v){RegSetKeyValueW(HKEY_CURRENT_USER,KEY,n,REG_DWORD,&v,4);}
enum{T_ADD,T_PAUSE,T_RES,T_SET,T_LIB,T_OPEN,T_EXIT,T_LANG,T_DEC,T_API,T_FPS,T_LOW,T_COV,T_AUTO,T_ON,T_OFF,T_ASK,T_NONE,T_CPU,T_EMPTY,T_ERR,T_COPY,T_FIT,T_BARS,T_SND,T_VOL,T_MUS,T_FILL,T_STR,T_WHOLE,T_VID,T_PICK,T_UPD};
static const wchar_t* TR[][4]={
{L"+ Добавить",L"+ Add",L"+ Додати",L"+ 添加"},{L"Пауза",L"Pause",L"Пауза",L"暂停"},{L"Продолжить",L"Resume",L"Продовжити",L"继续"},{L"Настройки",L"Settings",L"Налаштування",L"设置"},
{L"Мои обои",L"My wallpapers",L"Мої шпалери",L"我的壁纸"},{L"Открыть",L"Open",L"Відкрити",L"打开"},{L"Выход",L"Exit",L"Вихід",L"退出"},{L"Язык",L"Language",L"Мова",L"语言"},
{L"Декодер",L"Decoder",L"Декодер",L"解码器"},{L"Движок вывода",L"Renderer",L"Рушій виведення",L"渲染引擎"},{L"Лимит FPS",L"FPS limit",L"Ліміт FPS",L"帧率限制"},{L"Режим слабого ПК",L"Low-end PC mode",L"Режим слабкого ПК",L"低配电脑模式"},
{L"Пауза под окнами",L"Pause when covered",L"Пауза під вікнами",L"被遮挡时暂停"},{L"Запуск с Windows",L"Start with Windows",L"Запуск з Windows",L"开机启动"},{L"вкл",L"on",L"увімк",L"开"},{L"выкл",L"off",L"вимк",L"关"},
{L"Удалить?",L"Delete?",L"Видалити?",L"删除？"},{L"нет",L"none",L"немає",L"无"},{L"процессор",L"CPU",L"процесор",L"CPU 软解"},{L"Перетащите сюда видео или картинку",L"Drop a video or picture here",L"Перетягніть сюди відео або картинку",L"将视频或图片拖到这里"},
{L"Не найден mpv\\mpv.exe",L"mpv\\mpv.exe not found",L"Не знайдено mpv\\mpv.exe",L"找不到 mpv\\mpv.exe"},{L"Не удалось скопировать файл",L"Could not copy the file",L"Не вдалося скопіювати файл",L"无法复制文件"},
{L"Растяжение",L"Scaling",L"Розтягування",L"缩放方式"},{L"Обрезать чёрные полосы",L"Crop black bars",L"Обрізати чорні смуги",L"裁剪黑边"},{L"Звук",L"Sound",L"Звук",L"声音"},{L"Громкость",L"Volume",L"Гучність",L"音量"},{L"Файл музыки",L"Music file",L"Файл музики",L"音乐文件"},
{L"заполнить",L"fill",L"заповнити",L"填充"},{L"растянуть",L"stretch",L"розтягнути",L"拉伸"},{L"целиком",L"fit",L"повністю",L"完整"},{L"из видео",L"from video",L"з відео",L"视频原声"},{L"выбрать",L"choose",L"вибрати",L"选择"},{L"Автообновление",L"Auto-update",L"Автооновлення",L"自动更新"}};
static const wchar_t* T(int i){return TR[i][cLang];}
static const wchar_t* DEC[]={L"auto-safe",L"d3d11va",L"nvdec",L"dxva2-copy",L"no"};
static const wchar_t* API[]={L"d3d11",L"opengl",L"vulkan"};
static const int FPS[]={0,30,24,15};

static wstring ExeDir(){wchar_t p[MAX_PATH];GetModuleFileNameW(0,p,MAX_PATH);wstring s=p;return s.substr(0,s.find_last_of(L'\\')+1);}
static wstring Lib(){return ExeDir()+L"wallpapers\\";}
static ULONGLONG FSize(const wstring& p){WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a))return ~0ULL;return ((ULONGLONG)a.nFileSizeHigh<<32)|a.nFileSizeLow;}
static void Repaint();

// ---------- сильное размытие: три прохода box blur по уменьшенной картинке ----------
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
static void MakeBlur(){
  const int w=460,h=300;
  Bitmap* b=new Bitmap(w,h,PixelFormat32bppARGB);
  {Graphics g(b);LinearGradientBrush bg(Point(0,0),Point(w,h),Color(255,28,52,120),Color(255,120,50,130));g.FillRectangle(&bg,0,0,w,h);
   Bitmap* t=gItems.empty()?0:gItems[0].thumb;for(auto& it:gItems)if(it.name==gCur&&it.thumb)t=it.thumb;
   if(t){ColorMatrix cm={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,0.75f,0},{0,0,0,0,1}}};ImageAttributes ia;ia.SetColorMatrix(&cm);
     g.DrawImage(t,Rect(0,0,w,h),0,0,t->GetWidth(),t->GetHeight(),UnitPixel,&ia);}}
  BitmapData d;Rect r(0,0,w,h);b->LockBits(&r,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&d);
  std::vector<DWORD> p((DWORD*)d.Scan0,(DWORD*)d.Scan0+w*h);
  b->UnlockBits(&d);
  delete gBlur;gBlur=b;Repaint();
}

// ---------- рисование ----------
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
static void Button(Graphics& g,std::vector<Hit>& hits,int hover,int id,RectF r,const wstring& s,bool accent=false){
  Glass(g,r,r.Height/2,hover==id?70:30);
  if(accent){GraphicsPath p;Round(p,r,r.Height/2);SolidBrush b(Color(hover==id?190:150,30,130,255));g.FillPath(&b,&p);}
  Text(g,s,r,14,StringAlignmentCenter);hits.push_back({r,id});
}
static void Backdrop(Graphics& g,float w,float h){
  gFlat=cLow;g.Clear(Color(0,0,0,0));GraphicsPath p;Round(p,RectF(0,0,w,h),22);
  if(gLive){AddShape(0,0,w*gK,h*gK,22*gK,.0f,0,100000);return;}
  SolidBrush b(gFlat?Color(255,24,24,27):Color(150,14,16,22));g.FillPath(&b,&p);
}
static wstring MusicPath(){wchar_t f[MAX_PATH]=L"";DWORD z=sizeof(f);RegGetValueW(HKEY_CURRENT_USER,KEY,L"Music",RRF_RT_REG_SZ,0,f,&z);return f;}
static wstring SetName(int i){const int n[]={T_LANG,T_DEC,T_API,T_FPS,T_LOW,T_COV,T_AUTO,T_FIT,T_BARS,T_SND,T_VOL,T_MUS,T_UPD};return T(n[i]);}
static wstring SetValue(int i){
  const wchar_t* lang[]={L"Русский",L"English",L"Українська",L"中文"};
  switch(i){case 0:return lang[cLang];case 1:return cDec==4?T(T_CPU):DEC[cDec];case 2:return API[cApi];
    case 3:return cFps?std::to_wstring(FPS[cFps]):T(T_NONE);case 4:return T(cLow?T_ON:T_OFF);case 5:return T(gCov?T_ON:T_OFF);
    case 7:return T(T_FILL+cFit);case 8:return T(cCrop?T_ON:T_OFF);case 9:return T(cSnd==0?T_OFF:cSnd==1?T_VID:T_MUS);
    case 12:return T(cUpd?T_ON:T_OFF);
    case 10:return std::to_wstring(25*(cVol+1))+L"%";
    case 11:{wstring f=MusicPath();return f.empty()?wstring(T(T_PICK)):f.substr(f.find_last_of(L'\\')+1);}}
  return T(gAuto?T_ON:T_OFF);
}
// id: 1 добавить, 2 пауза, 3 настройки, 4 свернуть, 5 закрыть, 100+ настройки, 1000+ обои, 5000+ удалить
static void DrawMain(Graphics& g){
  gHits.clear();Backdrop(g,WW,WH);
  Text(g,L"QuietWall",RectF(24,12,200,30),18,StringAlignmentNear,true);
  Button(g,gHits,gHover,4,RectF(WW-86,14,28,28),L"–");Button(g,gHits,gHover,5,RectF(WW-48,14,28,28),L"×");
  Glass(g,RectF(16,56,WW-32,58),29,22);
  Button(g,gHits,gHover,1,RectF(24,64,150,42),T(T_ADD),true);
  Button(g,gHits,gHover,2,RectF(184,64,150,42),T(gUser?T_RES:T_PAUSE));
  Button(g,gHits,gHover,3,RectF(WW-214,64,190,42),T(gSettings?T_LIB:T_SET));
  RectF panel(16,126,WW-32,WH-142);Glass(g,panel,24,16);
  if(gSettings){
    for(int i=0;i<13;i++){RectF r(32+(i/7)*432.f,142+(i%7)*62.f,424,52);Glass(g,r,16,gHover==100+i?60:20);
      Text(g,SetName(i),RectF(r.X+16,r.Y,230,r.Height),14);
      Button(g,gHits,gHover,100+i,RectF(r.GetRight()-170,r.Y+8,158,36),SetValue(i));gHits.back().r=r;}
  }else{
    g.SetClip(RectF(16,130,WW-32,WH-150));gTop=130;gBot=WH-20;
    if(gItems.empty())Text(g,T(T_EMPTY),panel,18,StringAlignmentCenter,false,190);
    for(size_t i=0;i<gItems.size();i++){
      RectF r(32+(i%4)*216.f,142+(i/4)*170.f-gScroll,208,158);
      if(r.GetBottom()<130||r.Y>WH-20)continue;
      bool over=gHover==(int)(1000+i)||gHover==(int)(5000+i),cur=gItems[i].name==gCur;
      Glass(g,r,16,over?65:25);
      RectF pic(r.X+8,r.Y+8,192,112);GraphicsPath p;Round(p,pic,11);
      g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
      GraphicsState st=g.Save();g.SetClip(&p,CombineModeIntersect);
      if(gItems[i].thumb)g.DrawImage(gItems[i].thumb,pic);else{SolidBrush b(Color(90,0,0,0));g.FillRectangle(&b,pic);}
      g.Restore(st);
      if(cur){Pen pen(Color(255,90,180,255),2.5f);GraphicsPath q;Round(q,r,16);g.DrawPath(&pen,&q);}
      Text(g,gItems[i].name,RectF(r.X+10,r.Y+124,188,28),13,StringAlignmentCenter);
      gHits.push_back({r,(int)(1000+i)});
      if(over){bool ask=gAsk==(int)i;RectF x(r.GetRight()-(ask?96.f:42.f),r.Y+14,ask?82.f:28.f,28);
        GraphicsPath q;Round(q,x,14);SolidBrush b(ask?Color(230,200,50,60):Color(170,0,0,0));g.FillPath(&b,&q);
        Text(g,ask?T(T_ASK):L"×",x,14,StringAlignmentCenter);gHits.push_back({x,(int)(5000+i)});}
    }
    g.ResetClip();gTop=0;gBot=1e9f;
  }
  if(!gToast.empty()){RectF r(WW/2-200,WH-62,400,38);GraphicsPath p;Round(p,r,19);SolidBrush b(Color(220,170,45,60));g.FillPath(&b,&p);Text(g,gToast,r,14,StringAlignmentCenter);}
}
static void DrawMenu(Graphics& g){
  gMenuHits.clear();Backdrop(g,240,208);Glass(g,RectF(1,1,238,206),18,12);
  const int t[]={T_OPEN,T_PAUSE,T_SET,T_EXIT};
  for(int i=0;i<4;i++){RectF r(8,8+i*48.f,224,44);if(gMenuHover==i+1)Glass(g,r,14,55);
    Text(g,T(i==1&&gUser?T_RES:t[i]),RectF(r.X+16,r.Y,200,r.Height),15);gMenuHits.push_back({r,i+1});}
}
static int HitTest(std::vector<Hit>& v,LPARAM l){PointF p(GET_X_LPARAM(l)/K,GET_Y_LPARAM(l)/K);
  for(int i=(int)v.size()-1;i>=0;i--)if(v[i].r.Contains(p))return v[i].id;return 0;}

// ---------- обои ----------
static void Stop(){if(gProc){TerminateProcess(gProc,0);WaitForSingleObject(gProc,2000);CloseHandle(gProc);gProc=0;}}
static HANDLE Spawn(wstring c){
  STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi;
  if(!CreateProcessW(0,&c[0],0,0,FALSE,CREATE_NO_WINDOW,0,0,&si,&pi))return 0;
  AssignProcessToJobObject(gJob,pi.hProcess);CloseHandle(pi.hThread);return pi.hProcess;
}
static void Music(){
  if(gMus){TerminateProcess(gMus,0);WaitForSingleObject(gMus,2000);CloseHandle(gMus);gMus=0;}
  gMusPause=false;gMusMute=false;wstring f=MusicPath();
  if(cSnd==2&&!f.empty())gMus=Spawn(L"\""+ExeDir()+L"mpv\\mpv.exe\" --no-config --media-controls=no --input-media-keys=no --no-video --force-window=no --mute=yes --loop-file=inf --volume="+std::to_wstring(25*(cVol+1))+L" --input-ipc-server=" PIPE2 L" \""+f+L"\"");
}
static void Toast(const wchar_t* s){gToast=s;SetTimer(gMain,2,3500,0);Repaint();}
#include "still.h"
static void Play(const wstring& name){
  Stop();gSentPause=false;gSentMute=false;gCur=name;MakeBlur();
  wstring c=L"\""+ExeDir()+L"mpv\\mpv.exe\" --wid="+std::to_wstring((unsigned long long)(UINT_PTR)gWall)+
   L" --no-config --media-controls=no --input-media-keys=no --loop-file=inf --image-display-duration=inf --profile=fast --no-osc --no-osd-bar --osd-level=0 --no-input-default-bindings"
   L" --gpu-api="+API[cApi]+L" --hwdec="+(cFps&&cDec<3?L"auto-copy-safe":DEC[cDec])+
   (cFps?L" --vf=fps="+std::to_wstring(FPS[cFps]):wstring())+
   (cLow?L" --vd-lavc-skiploopfilter=all --vd-lavc-fast --framedrop=decoder+vo --dither-depth=no":L"")+
   (cSnd==1?L" --mute=yes --volume="+std::to_wstring(25*(cVol+1))+L" --log-file=\""+ExeDir()+L"sound.log\"":wstring(L" --no-audio"))+
   (cFit==0?L" --panscan=1.0":cFit==1?L" --keepaspect=no":L"")+
   (cCrop?L" --script=\""+ExeDir()+L"autocrop.lua\"":wstring())+
   L" --input-ipc-server=" PIPE L" \""+Lib()+name+L"\"";
  STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi;
  if(!CreateProcessW(0,&c[0],0,0,FALSE,CREATE_NO_WINDOW,0,0,&si,&pi)){Toast(T(T_ERR));return;}
  AssignProcessToJobObject(gJob,pi.hProcess);CloseHandle(pi.hThread);gProc=pi.hProcess;
  SetLayeredWindowAttributes(gWall,0,0,LWA_ALPHA);gReveal=1;Still(name);
  RegSetKeyValueW(HKEY_CURRENT_USER,KEY,L"File",REG_SZ,name.c_str(),(name.size()+1)*2);
}
static BOOL CALLBACK FindApp(HWND w,LPARAM out){
  if(!IsWindowVisible(w)||IsIconic(w)||!GetWindowTextLengthW(w))return TRUE;
  if(GetWindowLongW(w,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT))return TRUE;
  DWORD cloaked=0,pid=0;DwmGetWindowAttribute(w,14,&cloaked,4);GetWindowThreadProcessId(w,&pid);
  if(cloaked||pid==GetCurrentProcessId())return TRUE;
  wchar_t c[64];GetClassNameW(w,c,64);if(!lstrcmpW(c,L"Progman")||!lstrcmpW(c,L"WorkerW")||!lstrcmpW(c,L"Shell_TrayWnd"))return TRUE;
  RECT r;GetWindowRect(w,&r);if(r.right-r.left<120||r.bottom-r.top<80)return TRUE;
  if(GetWindow(w,GW_OWNER)&&!(GetWindowLongW(w,GWL_EXSTYLE)&WS_EX_APPWINDOW))return TRUE;
  if(!lstrcmpW(c,L"Shell_SecondaryTrayWnd")||!lstrcmpW(c,L"CEF-OSC-WIDGET"))return TRUE;
  static HWND last;if(w!=last){last=w;wchar_t t[128]=L"";GetWindowTextW(w,t,128);
    char u[600],line[800];WideCharToMultiByte(CP_UTF8,0,t,-1,u,600,0,0);DWORD n;
    int len=wsprintfA(line,"sound muted by window: %ls | %s\r\n",c,u);
    wchar_t path[MAX_PATH+32];GetTempPathW(MAX_PATH,path);lstrcatW(path,L"QuietWall_sound.log");
    HANDLE f=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ,0,OPEN_ALWAYS,0,0);
    if(f!=INVALID_HANDLE_VALUE){WriteFile(f,line,len,&n,0);CloseHandle(f);}}
  *(bool*)out=true;return FALSE;
}
static bool AnyApp(){bool f=false;EnumWindows(FindApp,(LPARAM)&f);return f;}
// канал mpv принимает одно подключение за раз: если занят, ждём и пробуем ещё
static bool Send(const wchar_t* pipe,const std::string& m){
  for(int i=0;i<20;i++){
    HANDLE p=CreateFileW(pipe,GENERIC_WRITE,0,0,OPEN_EXISTING,0,0);
    if(p!=INVALID_HANDLE_VALUE){DWORD n;BOOL ok=WriteFile(p,m.data(),(DWORD)m.size(),&n,0);CloseHandle(p);return ok;}
    Sleep(5);}
  return false;
}
static std::string MuteCmd(bool on){return on?"no-osd set mute yes\n":"no-osd set mute no\n";}
static std::string PauseCmd(bool on){return on?"no-osd set pause yes\n":"no-osd set pause no\n";}
static Bitmap* Fit(Bitmap& src){
  int W=src.GetWidth(),H=src.GetHeight();
  auto dark=[&](bool col,int i){int n=col?H:W;for(int j=0;j<n;j+=4){Color c;src.GetPixel(col?i:j,col?j:i,&c);if(c.GetR()>20||c.GetG()>20||c.GetB()>20)return false;}return true;};
  int l=0,r=0,t=0,b=0;while(l<W/4&&dark(true,l))l++;while(r<W/4&&dark(true,W-1-r))r++;while(t<H/4&&dark(false,t))t++;while(b<H/4&&dark(false,H-1-b))b++;
  bool x=l>2&&abs(l-r)<=max(3,W/80),y=t>2&&abs(t-b)<=max(3,H/80);
  float sx=0,sy=0,sw=(float)W,sh=(float)H;
  if(x&&!y){sx=l+1.f;sw=W-l-r-2.f;} if(y&&!x){sy=t+1.f;sh=H-t-b-2.f;}
  const float a=384.f/224;
  if(sw/sh>a){float n=sh*a;sx+=(sw-n)/2;sw=n;}else{float n=sw/a;sy+=(sh-n)/2;sh=n;}
  Bitmap* out=new Bitmap(384,224,PixelFormat32bppPARGB);Graphics g(out);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  g.DrawImage(&src,RectF(0,0,384,224),sx,sy,sw,sh,UnitPixel);return out;
}
static Bitmap* Thumb(const wstring& path){
  Bitmap* out=0;IShellItemImageFactory* f=0;
  {Bitmap src(path.c_str());if(src.GetLastStatus()==Ok&&src.GetWidth())return Fit(src);}
  if(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(),0,IID_PPV_ARGS(&f)))){
    HBITMAP b=0;SIZE s={384,224};
    if(SUCCEEDED(f->GetImage(s,SIIGBF_BIGGERSIZEOK,&b))){
      Bitmap* src=Bitmap::FromHBITMAP(b,0);
      if(src){out=Fit(*src);delete src;}
      DeleteObject(b);}
    f->Release();}
  return out;
}
static void Refresh(){
  for(auto& i:gItems)delete i.thumb;gItems.clear();gAsk=-1;
  WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW((Lib()+L"*").c_str(),&d);if(h==INVALID_HANDLE_VALUE)return;
  do if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))gItems.push_back({d.cFileName,Thumb(Lib()+d.cFileName)});while(FindNextFileW(h,&d));FindClose(h);
}
static void Import(const wstring& src){
  wstring n=src.substr(src.find_last_of(L'\\')+1),name=n;
  for(int i=2;FSize(Lib()+name)!=~0ULL&&FSize(Lib()+name)!=FSize(src);i++)name=std::to_wstring(i)+L"_"+n;
  if(FSize(Lib()+name)==~0ULL){SetCursor(LoadCursorW(0,IDC_WAIT));
    if(!CopyFileW(src.c_str(),(Lib()+name).c_str(),TRUE)){Toast(T(T_COPY));return;}
    Refresh();}
  Play(name);
}
static void Pick(){
  wchar_t f[MAX_PATH]=L"";OPENFILENAMEW o={sizeof(o)};o.hwndOwner=gMain;o.lpstrFile=f;o.nMaxFile=MAX_PATH;
  o.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;if(GetOpenFileNameW(&o))Import(f);
}
static void Autostart(bool on){
  wchar_t e[MAX_PATH+16]=L"\"";GetModuleFileNameW(0,e+1,MAX_PATH);lstrcatW(e,L"\" --tray");
  if(on)RegSetKeyValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi",REG_SZ,e,(lstrlenW(e)+1)*2);else RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi");
}
static void Attach(){
  HWND pm=FindWindowW(L"Progman",0);DWORD_PTR res;SendMessageTimeoutW(pm,0x052C,0xD,1,SMTO_NORMAL,1000,&res);
  HWND parent=0,after=0,def=FindWindowExW(pm,0,L"SHELLDLL_DefView",0);
  if(def&&FindWindowExW(pm,0,L"WorkerW",0)){parent=pm;after=def;}
  else{HWND t=0;while((t=FindWindowExW(0,t,L"WorkerW",0)))if(FindWindowExW(t,0,L"SHELLDLL_DefView",0)){parent=FindWindowExW(0,t,L"WorkerW",0);break;}}
  if(!parent)parent=pm;
  int w=GetSystemMetrics(SM_CXSCREEN),h=GetSystemMetrics(SM_CYSCREEN);
  gWall=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE,L"STATIC",0,WS_POPUP|WS_CLIPCHILDREN,0,0,w,h,0,0,0,0);
  SetLayeredWindowAttributes(gWall,0,255,LWA_ALPHA);SetWindowLongPtrW(gWall,GWL_STYLE,WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN);SetParent(gWall,parent);
  POINT p={0,0};MapWindowPoints(0,parent,&p,1);SetWindowPos(gWall,after?after:HWND_TOP,p.x,p.y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
  if(!parent)ShowWindow(gWall,SW_HIDE);
}
static bool gRestart,gStale,gWasFull;
static bool Covered(){
  HWND f=GetForegroundWindow();if(!f||f==gMain||f==gMenu)return false;
  // невидимое или служебное окно, оставшееся после игры, обои не закрывает
  if(!IsWindowVisible(f)||IsIconic(f)||(GetWindowLongW(f,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT)))return false;
  DWORD cl=0;DwmGetWindowAttribute(f,14,&cl,4);if(cl)return false;
  wchar_t c[64];GetClassNameW(f,c,64);if(!lstrcmpW(c,L"Progman")||!lstrcmpW(c,L"WorkerW")||!lstrcmpW(c,L"Shell_TrayWnd"))return false;
  if(MonitorFromWindow(f,MONITOR_DEFAULTTONEAREST)!=MonitorFromWindow(gWall,MONITOR_DEFAULTTOPRIMARY))return false;
  if(IsZoomed(f))return true;RECT r;GetWindowRect(f,&r);
  return r.right-r.left>=GetSystemMetrics(SM_CXSCREEN)&&r.bottom-r.top>=GetSystemMetrics(SM_CYSCREEN);
}
// ---------- окна ----------
static void Rounded(HWND h,int w,int ht,int rad){
  DWORD pref=2;if(DwmSetWindowAttribute(h,33,&pref,4)!=S_OK)SetWindowRgn(h,CreateRoundRectRgn(0,0,w+1,ht+1,rad*2,rad*2),TRUE);
}
static void Show(){ShowWindow(gMain,SW_SHOWNORMAL);SetForegroundWindow(gMain);Repaint();}
static void Setting(int i){
  if(i==0){cLang=(cLang+1)%4;Put(L"Lang",cLang);}
  if(i==1){cDec=(cDec+1)%5;Put(L"Dec",cDec);}
  if(i==2){cApi=(cApi+1)%3;Put(L"Api",cApi);}
  if(i==3){cFps=(cFps+1)%4;Put(L"Fps",cFps);}
  if(i==4){cLow=!cLow;Put(L"Low",cLow);cFps=cLow?1:0;Put(L"Fps",cFps);}
  if(i==5){gCov=!gCov;Put(L"Cov",gCov);}
  if(i==6){gAuto=!gAuto;Autostart(gAuto);}
  if(i==7){cFit=(cFit+1)%3;Put(L"Fit",cFit);}
  if(i==8){cCrop=!cCrop;Put(L"Crop",cCrop);}
  if(i==9){cSnd=(cSnd+1)%3;Put(L"Snd",cSnd);}
  if(i==10){cVol=(cVol+1)%4;Put(L"Vol",cVol);if(cSnd==0){cSnd=1;Put(L"Snd",1);}}
  if(i==11){wchar_t f[MAX_PATH]=L"";OPENFILENAMEW o={sizeof(o)};o.hwndOwner=gMain;o.lpstrFile=f;o.nMaxFile=MAX_PATH;
    o.lpstrFilter=L"Audio\0*.mp3;*.flac;*.wav;*.ogg;*.m4a;*.aac;*.opus;*.wma\0*.*\0*.*\0";o.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&o))return;
    RegSetKeyValueW(HKEY_CURRENT_USER,KEY,L"Music",REG_SZ,f,(lstrlenW(f)+1)*2);cSnd=2;Put(L"Snd",2);}
  if(((i>=1&&i<=4)||(i>=7&&i<=10)||i==11)&&!gCur.empty())Play(gCur);
  if(i>=9&&i<=11)Music();
  if(i==12){cUpd=!cUpd;Put(L"Upd",cUpd);if(cUpd)RegDeleteKeyValueW(HKEY_CURRENT_USER,KEY,L"Tried");}
  if((i==7||i==8)&&!gCur.empty())Still(gCur);
}
static void Click(int id){
  if(id<5000||id-5000!=gAsk)gAsk=-1;
  if(id==1)Pick();if(id==2)gUser=!gUser;if(id==3)gSettings=!gSettings;if(id==4||id==5)ShowWindow(gMain,SW_HIDE);
  if(id>=100&&id<113)Setting(id-100);
  if(id>=1000&&id<5000&&id-1000<(int)gItems.size())Play(gItems[id-1000].name);
  if(id>=5000&&id-5000<(int)gItems.size()){int i=id-5000;
    if(gAsk!=i)gAsk=i;else{wstring n=gItems[i].name;if(n==gCur){Stop();gCur.clear();}DeleteFileW((Lib()+n).c_str());Refresh();MakeBlur();}}
  Repaint();
}
#include "layer.h"
static void AddShape(float x,float y,float w,float h,float r,float a,float t,float b){gShapes.push_back({x,y,w,h,r,a,t,b});}
static void Repaint(){gFlat=cLow;if(gMain&&IsWindowVisible(gMain))Present(gMain,K,DrawMain);if(gMenu&&IsWindowVisible(gMenu))Present(gMenu,K,DrawMenu);}
#include "update.h"
static LRESULT CALLBACK MenuProc(HWND h,UINT m,WPARAM w,LPARAM l){
  if(m==WM_PAINT){ValidateRect(h,0);Repaint();return 0;}
  if(m==WM_MOUSEMOVE){int i=HitTest(gMenuHits,l);if(i!=gMenuHover){gMenuHover=i;Repaint();}return 0;}
  if((m==WM_ACTIVATE&&LOWORD(w)==WA_INACTIVE)||(m==WM_KEYDOWN&&w==VK_ESCAPE)){ShowWindow(h,SW_HIDE);return 0;}
  if(m==WM_LBUTTONUP){int i=HitTest(gMenuHits,l);if(!i)return 0;ShowWindow(h,SW_HIDE);
    if(i==1){gSettings=false;Show();}if(i==2){gUser=!gUser;Repaint();}if(i==3){gSettings=true;Show();}if(i==4)DestroyWindow(gMain);return 0;}
  return DefWindowProcW(h,m,w,l);
}
static void Menu(){
  int W=(int)(240*K),H=(int)(208*K);POINT p;GetCursorPos(&p);MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
  int x=p.x+W>mi.rcWork.right?mi.rcWork.right-W-8:p.x,y=p.y+H>mi.rcWork.bottom?mi.rcWork.bottom-H-8:p.y;
  gMenuHover=0;SetWindowPos(gMenu,HWND_TOPMOST,x,y,W,H,SWP_SHOWWINDOW);SetForegroundWindow(gMenu);Repaint();
}
static NOTIFYICONDATAW gNid;
// журнал пауз со временем: %TEMP%\QuietWall_state.log
static void State(bool stop,bool mute,bool sent){
  static int last=-1;static ULONGLONG prev;ULONGLONG now=GetTickCount64();int gap=prev?(int)(now-prev):0;prev=now;
  bool alive=gProc&&WaitForSingleObject(gProc,0)==WAIT_TIMEOUT;
  int s=stop|mute<<1|sent<<2|alive<<3;if(s==last&&gap<3000)return;last=s;
  wchar_t p[MAX_PATH+32];GetTempPathW(MAX_PATH,p);lstrcatW(p,L"QuietWall_state.log");
  HANDLE f=CreateFileW(p,FILE_APPEND_DATA,FILE_SHARE_READ,0,OPEN_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return;
  wchar_t c[64]=L"";GetClassNameW(GetForegroundWindow(),c,64);
  SYSTEMTIME t;GetLocalTime(&t);char o[300];DWORD n;
  int len=wsprintfA(o,"%02d:%02d:%02d pause=%d mute=%d delivered=%d player=%d gap=%dms window=%ls\r\n",t.wHour,t.wMinute,t.wSecond,stop,mute,sent,alive,gap,c);
  WriteFile(f,o,len,&n,0);CloseHandle(f);
}
static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
  static UINT tb=RegisterWindowMessageW(L"TaskbarCreated");
  if(m==tb){Shell_NotifyIconW(NIM_ADD,&gNid);return 0;}
  switch(m){
  case WM_PAINT:ValidateRect(h,0);Repaint();return 0;
  case WM_MOVE:for(auto& g:gWins)if(g.h==h)GpuRender(g);return 0;
  case WM_ERASEBKGND:return 1;
  case WM_DISPLAYCHANGE:gStale=true;return 0;
  case WM_NCHITTEST:{POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);for(auto& v:gHits)if(v.r.Contains(PointF(p.x/K,p.y/K)))return HTCLIENT;
    return HTCAPTION;}
  case WM_MOUSEMOVE:{int i=HitTest(gHits,l);if(i!=gHover){gHover=i;Repaint();}
    TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
  case WM_MOUSELEAVE:gHover=0;gAsk=-1;Repaint();return 0;
  case WM_LBUTTONDOWN:gDown=HitTest(gHits,l);return 0;
  case WM_LBUTTONUP:{int i=HitTest(gHits,l),d=gDown;gDown=0;if(i&&i==d)Click(i);return 0;}
  case WM_MOUSEWHEEL:{int rows=((int)gItems.size()+3)/4,most=max(0,rows*170-440);
    gScroll=min(most,max(0,gScroll-GET_WHEEL_DELTA_WPARAM(w)/2));Repaint();return 0;}
  case WM_DROPFILES:{wchar_t f[MAX_PATH];std::vector<wstring> all;UINT n=DragQueryFileW((HDROP)w,0xFFFFFFFF,0,0);
    for(UINT i=0;i<n;i++)if(DragQueryFileW((HDROP)w,i,f,MAX_PATH))all.push_back(f);
    DragFinish((HDROP)w);gSettings=false;for(auto& x:all)Import(x);return 0;}
  case WM_TIMER:
    if(w==3){GpuTick();return 0;}
    if(w==2){KillTimer(h,2);gToast.clear();Repaint();}
    else{if(gReveal){gReveal++;if((gReveal>2&&WaitNamedPipeW(PIPE,1))||gReveal>8){SetLayeredWindowAttributes(gWall,0,255,LWA_ALPHA);gReveal=0;}}
      bool app=AnyApp(),cov=app&&Covered(),stop=gUser||(gCov&&cov),mute=cSnd&&app;
      // полный экран без рамки (игра): после выхода из неё нужен перезапуск
      bool full=cov&&!(GetWindowLongW(GetForegroundWindow(),GWL_STYLE)&WS_THICKFRAME);
      if(gWasFull&&!full)gStale=true;
      gWasFull=full;
      // звук и пауза уходят одним сообщением, иначе вторая команда теряется
      bool sent=gProc&&Send(PIPE,(cSnd==1?MuteCmd(mute):std::string())+PauseCmd(stop));
      if(sent)gSentPause=stop;
      if(gMus&&Send(PIPE2,MuteCmd(mute)+PauseCmd(gUser)))gMusPause=gUser;
      State(stop,mute,sent);
    }
    return 0;
  case WM_APP+1:if(gStale){gRestart=true;DestroyWindow(h);}else Show();return 0;
  case WM_APP:
    // перезапуск после игры только по левому щелчку, правый всегда открывает меню
    if(gStale&&l==WM_LBUTTONUP){gRestart=true;DestroyWindow(h);return 0;}
    if(l==WM_LBUTTONUP)Show();if(l==WM_RBUTTONUP)Menu();return 0;
  case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
  case WM_DESTROY:PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR cmd,int){
  bool quiet=strstr(cmd,"--tray")!=0;
  HWND old=FindWindowW(L"TOctl",0);
  if(old){wchar_t t[80]=L"";GetWindowTextW(old,t,80);
    if(lstrcmpW(t,TITLE)){DWORD pid;GetWindowThreadProcessId(old,&pid);HANDLE p=OpenProcess(PROCESS_TERMINATE|SYNCHRONIZE,FALSE,pid);
      if(p){TerminateProcess(p,0);WaitForSingleObject(p,3000);CloseHandle(p);}}
    else{if(!quiet)PostMessageW(old,WM_APP+1,0,0);return 0;}}
  CreateMutexW(0,TRUE,L"TihieOboiMutex");
  SetProcessDPIAware();CoInitializeEx(0,COINIT_APARTMENTTHREADED);
  GdiplusStartupInput in;ULONG_PTR token;GdiplusStartup(&token,&in,0);
  HDC sc=GetDC(0);K=GetDeviceCaps(sc,LOGPIXELSX)/96.f;ReleaseDC(0,sc);
  CreateDirectoryW(Lib().c_str(),0);
  gJob=CreateJobObjectW(0,0);JOBOBJECT_EXTENDED_LIMIT_INFORMATION j={};j.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  SetInformationJobObject(gJob,JobObjectExtendedLimitInformation,&j,sizeof(j));
  cLang=Get(L"Lang",0)%4;cDec=Get(L"Dec",0)%5;cApi=Get(L"Api",0)%3;cFps=Get(L"Fps",0)%4;cLow=Get(L"Low",0);gCov=Get(L"Cov",1);cFit=Get(L"Fit",0)%3;cCrop=Get(L"Crop",1);cSnd=Get(L"Snd",1)%3;cVol=Get(L"Vol",1)%4;cUpd=Get(L"Upd",1);
  if(!Get(L"Init",0)){Autostart(true);Put(L"Init",1);}
  gAuto=RegGetValueW(HKEY_CURRENT_USER,RUN,L"TihieOboi",RRF_RT_REG_SZ,0,0,0)==ERROR_SUCCESS;if(gAuto)Autostart(true);
  WNDCLASSW wc={};wc.lpfnWndProc=Proc;wc.hInstance=hi;wc.lpszClassName=L"TOctl";wc.hCursor=LoadCursorW(0,IDC_ARROW);wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(2));RegisterClassW(&wc);
  WNDCLASSW mc=wc;mc.lpfnWndProc=MenuProc;mc.lpszClassName=L"QWmenu";mc.style=CS_DROPSHADOW;RegisterClassW(&mc);
  int W=(int)(WW*K),H=(int)(WH*K);
  if(!GpuInit())gGpu=false;
  gMain=CreateWindowExW(WS_EX_APPWINDOW|GlassStyle(),L"TOctl",TITLE,WS_POPUP|WS_MINIMIZEBOX,(GetSystemMetrics(SM_CXSCREEN)-W)/2,(GetSystemMetrics(SM_CYSCREEN)-H)/2,W,H,0,0,hi,0);
  gMenu=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|GlassStyle(),L"QWmenu",L"",WS_POPUP,0,0,0,0,0,0,hi,0);
  GlassAttach(0,gMain);GlassAttach(1,gMenu);DragAcceptFiles(gMain,TRUE);
  for(UINT msg:{(UINT)WM_DROPFILES,(UINT)WM_COPYDATA,0x0049u})ChangeWindowMessageFilterEx(gMain,msg,MSGFLT_ALLOW,0);
  gNid={sizeof(gNid)};gNid.hWnd=gMain;gNid.uID=1;gNid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;gNid.uCallbackMessage=WM_APP;gNid.hIcon=wc.hIcon;lstrcpyW(gNid.szTip,L"QuietWall");
  for(int i=0;i<60&&!FindWindowW(L"Progman",0);i++)Sleep(500);
  Shell_NotifyIconW(NIM_ADD,&gNid);
  Attach();Refresh();MakeBlur();
  wchar_t last[MAX_PATH];DWORD sz=sizeof(last);
  if(!RegGetValueW(HKEY_CURRENT_USER,KEY,L"File",RRF_RT_REG_SZ,0,last,&sz)&&FSize(Lib()+last)!=~0ULL)Play(last);
  Music();
  gUser=strstr(cmd,"--paused")!=0;
  {HANDLE u=CreateThread(0,0,Updater,0,0,0);if(u)CloseHandle(u);}
  if(!quiet)Show();
  SetTimer(gMain,1,500,0);SetTimer(gMain,3,16,0);
  MSG msg;while(GetMessageW(&msg,0,0,0)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  Stop();Shell_NotifyIconW(NIM_DELETE,&gNid);DestroyWindow(gWall);
  if(gRestart){wchar_t e[MAX_PATH];GetModuleFileNameW(0,e,MAX_PATH);
    wstring c=L"\""+wstring(e)+L"\""+(gUser?L" --paused":L"");
    STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi;
    if(CreateProcessW(0,&c[0],0,0,FALSE,0,0,0,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}}
  return 0;
}
