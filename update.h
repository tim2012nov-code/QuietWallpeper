// тихое автообновление из GitHub Releases: только обычные релизы, файл сверяется по SHA-256
#include <winhttp.h>
#include <bcrypt.h>
#include "release.h"
static bool Fetch(const wstring& url,std::string& out){
  URL_COMPONENTS u={sizeof(u)};wchar_t host[256],path[2048];u.lpszHostName=host;u.dwHostNameLength=256;u.lpszUrlPath=path;u.dwUrlPathLength=2048;
  if(!WinHttpCrackUrl(url.c_str(),0,0,&u)||u.nScheme!=INTERNET_SCHEME_HTTPS)return false;
  bool ok=false;out.clear();
  HINTERNET s=WinHttpOpen(L"QuietWall",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0),c=s?WinHttpConnect(s,host,u.nPort,0):0;
  HINTERNET r=c?WinHttpOpenRequest(c,L"GET",path,0,0,0,WINHTTP_FLAG_SECURE):0;
  if(r&&WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){
    DWORD code=0,z=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&code,&z,0);
    if(code==200){std::vector<char> b(65536);DWORD n=0;
      while((ok=WinHttpReadData(r,b.data(),(DWORD)b.size(),&n))&&n&&out.size()<200000000)out.append(b.data(),n);}
  }
  if(r)WinHttpCloseHandle(r);if(c)WinHttpCloseHandle(c);if(s)WinHttpCloseHandle(s);return ok;
}
static std::string Sha256(const std::string& d){
  BCRYPT_ALG_HANDLE a;BYTE h[32]={0};if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0))return "";
  BCRYPT_HASH_HANDLE x;bool ok=!BCryptCreateHash(a,&x,0,0,0,0,0);
  if(ok){ok=!BCryptHashData(x,(PUCHAR)d.data(),(ULONG)d.size(),0)&&!BCryptFinishHash(x,h,32,0);BCryptDestroyHash(x);}
  BCryptCloseAlgorithmProvider(a,0);if(!ok)return "";
  std::string s;char t[3];for(BYTE c:h){wsprintfA(t,"%02x",c);s+=t;}return s;
}
static void UpdateOnce(){
  // портативную копию не трогаем: обновляется только установленная
  wchar_t local[MAX_PATH]=L"";SHGetFolderPathW(0,CSIDL_LOCAL_APPDATA,0,0,local);
  if(lstrcmpiW(ExeDir().c_str(),(wstring(local)+L"\\Programs\\QuietWall\\").c_str()))return;
  std::string json;if(!Fetch(L"https://api.github.com/repos/tim2012nov-code/QuietWallpeper/releases/latest",json))return;
  Release rel;if(!ParseRelease(json,VERA,rel))return;
  wstring tag(rel.tag.begin(),rel.tag.end()),url(rel.url.begin(),rel.url.end());
  wchar_t tried[64]=L"";DWORD z=sizeof(tried);RegGetValueW(HKEY_CURRENT_USER,KEY,L"Tried",RRF_RT_REG_SZ,0,tried,&z);
  if(tag==tried)return;  // этот релиз уже ставили: не зацикливаться
  std::string exe;if(!Fetch(url,exe)||Sha256(exe)!=rel.sha)return;
  wchar_t tmp[MAX_PATH];GetTempPathW(MAX_PATH,tmp);wstring f=wstring(tmp)+L"QuietWallUpdate.exe";
  HANDLE h=CreateFileW(f.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(h==INVALID_HANDLE_VALUE)return;
  DWORD w=0;bool ok=WriteFile(h,exe.data(),(DWORD)exe.size(),&w,0)&&w==exe.size();CloseHandle(h);if(!ok)return;
  RegSetKeyValueW(HKEY_CURRENT_USER,KEY,L"Tried",REG_SZ,tag.c_str(),(tag.size()+1)*2);
  wstring c=L"\""+f+L"\" /silent";STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi;
  if(CreateProcessW(0,&c[0],0,0,FALSE,0,0,0,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
}
static DWORD WINAPI Updater(void*){
  Sleep(30000);ULONGLONG next=0;
  for(;;){if(cUpd&&GetTickCount64()>=next){UpdateOnce();next=GetTickCount64()+6*3600*1000ULL;}
    if(!cUpd)next=0;Sleep(5000);}
}
