// разбор ответа GitHub /releases/latest
#include <string>
#include <stdio.h>
struct Release{std::string tag,url,sha;};
static std::string Field(const std::string& j,const char* name,size_t from){
  size_t k=j.find(std::string("\"")+name+"\":",from);if(k==std::string::npos)return "";
  k=j.find(':',k)+1;while(k<j.size()&&j[k]==' ')k++;if(k>=j.size()||j[k]!='"')return "";
  size_t e=j.find('"',k+1);return e==std::string::npos?"":j.substr(k+1,e-k-1);
}
static int Version(const std::string& s){int a=0,b=0,c=0;const char* p=s.c_str();if(*p=='v'||*p=='V')p++;
  if(sscanf(p,"%d.%d.%d",&a,&b,&c)<1)return -1;return a*1000000+b*1000+c;}
static bool ParseRelease(const std::string& j,const char* current,Release& r){
  if(j.find("\"prerelease\":true")!=std::string::npos||j.find("\"prerelease\": true")!=std::string::npos)return false;
  r.tag=Field(j,"tag_name",0);std::string low=r.tag;for(char& c:low)if(c>='A'&&c<='Z')c+=32;
  for(const char* bad:{"alpha","beta","rc","pre"})if(low.find(bad)!=std::string::npos)return false;
  if(Version(r.tag)<=Version(current))return false;
  size_t a=j.find("\"name\":\"QuietWallSetup.exe\"");if(a==std::string::npos)a=j.find("\"name\": \"QuietWallSetup.exe\"");
  if(a==std::string::npos)return false;
  std::string d=Field(j,"digest",a);r.url=Field(j,"browser_download_url",a);
  if(d.compare(0,7,"sha256:")||r.url.compare(0,19,"https://github.com/"))return false;
  r.sha=d.substr(7);return r.sha.size()==64;
}
