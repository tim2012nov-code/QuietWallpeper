// общее для программы и установщика: версия и возврат прежних обоев
#define VERA "2.1"
#define VER L"2.1"
static wstring Data(){wchar_t p[MAX_PATH]=L"";SHGetFolderPathW(0,CSIDL_APPDATA,0,0,p);wstring d=wstring(p)+L"\\QuietWall";CreateDirectoryW(d.c_str(),0);return d+L"\\";}
static wstring DeskGet(const wchar_t* n){wchar_t v[1024]=L"";DWORD z=sizeof(v);RegGetValueW(HKEY_CURRENT_USER,L"Control Panel\\Desktop",n,RRF_RT_REG_SZ,0,v,&z);return v;}
static void DeskSet(const wstring& file,const wstring& style,const wstring& tile){
  RegSetKeyValueW(HKEY_CURRENT_USER,L"Control Panel\\Desktop",L"WallpaperStyle",REG_SZ,style.c_str(),(style.size()+1)*2);
  RegSetKeyValueW(HKEY_CURRENT_USER,L"Control Panel\\Desktop",L"TileWallpaper",REG_SZ,tile.c_str(),(tile.size()+1)*2);
  SystemParametersInfoW(SPI_SETDESKWALLPAPER,0,(void*)file.c_str(),SPIF_UPDATEINIFILE|SPIF_SENDCHANGE);
}
