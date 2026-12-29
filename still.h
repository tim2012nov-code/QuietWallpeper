// первый кадр ролика ставится обоями Windows, чтобы при входе ничего не мигало
static volatile LONG gStillId;
static void KeepOld(){
  wchar_t v[8];DWORD z=sizeof(v);
  if(RegGetValueW(HKEY_CURRENT_USER,KEY,L"OldStyle",RRF_RT_REG_SZ,0,v,&z)==ERROR_SUCCESS)return;
  wstring old=DeskGet(L"WallPaper"),copy;
  if(!old.empty()){copy=Data()+L"old_wallpaper";size_t dot=old.find_last_of(L'.');
    copy+=dot!=wstring::npos&&old.size()-dot<6?old.substr(dot):L".jpg";
    if(!CopyFileW(old.c_str(),copy.c_str(),FALSE))return;}
  auto put=[](const wchar_t* n,const wstring& s){RegSetKeyValueW(HKEY_CURRENT_USER,KEY,n,REG_SZ,s.c_str(),(s.size()+1)*2);};
  put(L"OldWall",copy);put(L"OldTile",DeskGet(L"TileWallpaper"));put(L"OldStyle",DeskGet(L"WallpaperStyle"));
}
static DWORD WINAPI StillThread(void* arg){
  wstring* name=(wstring*)arg;LONG id=InterlockedIncrement(&gStillId);
  wstring dir=Data()+L"frame"+std::to_wstring(id),jpg=dir+L"\\00000001.jpg";CreateDirectoryW(dir.c_str(),0);DeleteFileW(jpg.c_str());
  wstring c=L"\""+ExeDir()+L"mpv\\mpv.exe\" --no-config --media-controls=no --no-audio --hwdec=no --frames=1 --vo=image --vo-image-format=jpg --vo-image-jpeg-quality=95 --vo-image-outdir=\""+dir+L"\" \""+Lib()+*name+L"\"";
  delete name;HANDLE p=Spawn(c);if(p){WaitForSingleObject(p,30000);CloseHandle(p);}
  if(id==gStillId){
    Bitmap src(jpg.c_str());
    if(src.GetLastStatus()==Ok){
      int W=src.GetWidth(),H=src.GetHeight(),x=0,y=0,w=W,h=H;
      if(cCrop){
        auto dark=[&](bool col,int i){int n=col?H:W;for(int k=0;k<n;k+=4){Color q;src.GetPixel(col?i:k,col?k:i,&q);if(q.GetR()>24||q.GetG()>24||q.GetB()>24)return false;}return true;};
        int l=0,r=0,t=0,b=0;while(l<W*7/20&&dark(true,l))l++;while(r<W*7/20&&dark(true,W-1-r))r++;while(t<H*7/20&&dark(false,t))t++;while(b<H*7/20&&dark(false,H-1-b))b++;
        if(l+r>8&&abs(l-r)<=max(8,W/50)){x=l;w=W-l-r;} if(t+b>8&&abs(t-b)<=max(8,H/50)){y=t;h=H-t-b;}
      }
      Bitmap out(w,h,PixelFormat24bppRGB);{Graphics g(&out);g.DrawImage(&src,Rect(0,0,w,h),x,y,w,h,UnitPixel);}
      CLSID bmp={0x557cf400,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
      wstring still=Data()+L"still.bmp";
      if(out.Save(still.c_str(),&bmp,0)==Ok&&id==gStillId){KeepOld();DeskSet(still,cFit==0?L"10":cFit==1?L"2":L"6",L"0");}
    }
  }
  DeleteFileW(jpg.c_str());RemoveDirectoryW(dir.c_str());return 0;
}
static void Still(const wstring& name){HANDLE t=CreateThread(0,0,StillThread,new wstring(name),0,0);if(t)CloseHandle(t);}
