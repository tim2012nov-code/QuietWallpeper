// Стекло на видеокарте: захват через Desktop Duplication, размытие и преломление в шейдерах
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <d3dcompiler.h>
#include <stdio.h>
struct Shape{float x,y,w,h,rad,white,top,bot;};
struct CB{float rect[4],par[4],size[4];};  // par: радиус, белизна, верх, низ; size: цель xy, направление
static const char* HLSL=R"(
cbuffer C:register(b0){float4 rect,par,size;};
Texture2D T:register(t0);SamplerState S:register(s0);
struct V{float4 p:SV_Position;float2 uv:TEXCOORD;};
V vs(uint i:SV_VertexID){V o;o.uv=float2((i<<1)&2,i&2);o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;}
float4 copy(V i):SV_Target{return T.Sample(S,i.uv);}
float4 blur(V i):SV_Target{float w[5]={.227,.194,.122,.054,.016};float4 c=T.Sample(S,i.uv)*w[0];
 for(int k=1;k<5;k++){float2 d=size.zw*k*1.5;c+=(T.Sample(S,i.uv+d)+T.Sample(S,i.uv-d))*w[k];}return c;}
float4 glass(V i):SV_Target{
 float2 p=i.p.xy,half_=rect.zw*.5,q=p-rect.xy-half_;
 if(p.y<par.z||p.y>par.w)discard;
 float r=min(par.x,min(half_.x,half_.y));float2 a=abs(q)-half_+r;
 float d=length(max(a,0))+min(max(a.x,a.y),0)-r;float cover=saturate(.5-d);if(cover<=0)discard;
 float2 n=length(max(a,0))>0?normalize(max(a,0)):(a.x>a.y?float2(1,0):float2(0,1));n*=sign(q+.0001);
 float e=saturate(1+d/18);float2 uv=(p-n*e*e*22)/size.xy;
 float3 c=T.Sample(S,uv).rgb;float l=dot(c,float3(.3,.6,.1));c=lerp(l.xxx,c,1.25)*.62+.035;
 c=lerp(c,1,par.y);
 float light=abs(dot(n,normalize(float2(1,1))));
 float rim=saturate(1-abs(d+1.1)/1.1)*(.10+.42*light*light)+e*e*e*.05;
 c=lerp(c,1,saturate(rim));return float4(c*cover,cover);}
)";
static ID3D11Device* gDev;static ID3D11DeviceContext* gCtx;static IDXGIFactory2* gFac;static IDCompositionDevice* gDc;
static ID3D11VertexShader* gVS;static ID3D11PixelShader *gCopy,*gBlurPS,*gGlassPS;static ID3D11Buffer* gCbuf;static ID3D11SamplerState* gSmp;static ID3D11BlendState* gBlend;
static IDXGIOutputDuplication* gDup;static HMONITOR gDupMon;static RECT gOut;static ID3D11Texture2D* gScreen;
struct Tex{ID3D11Texture2D* t=0;ID3D11ShaderResourceView* s=0;ID3D11RenderTargetView* r=0;
  void free(){if(r)r->Release();if(s)s->Release();if(t)t->Release();t=0;s=0;r=0;}};
struct GWin{HWND h=0;int w=0,ht=0;IDXGISwapChain1* sc=0;IDCompositionTarget* tg=0;IDCompositionVisual* vis=0;Tex win,a,b,ui;std::vector<Shape> shapes;};
static GWin gWins[2];static std::vector<Shape> gShapes;static bool gGpu;
static void GpuLog(const char* what,HRESULT hr){
  wchar_t p[MAX_PATH];GetTempPathW(MAX_PATH,p);lstrcatW(p,L"QuietWall_gpu.log");FILE* f=_wfopen(p,L"a");if(f){fprintf(f,"%s 0x%08lX\n",what,hr);fclose(f);}
}
#define CHK(x) {HRESULT hr_=(x);if(FAILED(hr_)){GpuLog(#x,hr_);return false;}}
static bool Make(Tex& t,int w,int h){
  t.free();D3D11_TEXTURE2D_DESC d={(UINT)w,(UINT)h,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET,0,0};
  CHK(gDev->CreateTexture2D(&d,0,&t.t));CHK(gDev->CreateShaderResourceView(t.t,0,&t.s));CHK(gDev->CreateRenderTargetView(t.t,0,&t.r));return true;
}
static bool GpuShaders(){
  HMODULE m=LoadLibraryW(L"d3dcompiler_47.dll");if(!m){GpuLog("d3dcompiler_47",0);return false;}
  pD3DCompile comp=(pD3DCompile)(void*)GetProcAddress(m,"D3DCompile");
  auto build=[&](const char* fn,const char* prof,ID3DBlob** out){ID3DBlob* err=0;HRESULT hr=comp(HLSL,strlen(HLSL),0,0,0,fn,prof,0,0,out,&err);
    if(FAILED(hr))GpuLog(err?(const char*)err->GetBufferPointer():fn,hr);return SUCCEEDED(hr);};
  ID3DBlob* b;if(!build("vs","vs_4_0",&b))return false;CHK(gDev->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&gVS));b->Release();
  const char* n[]={"copy","blur","glass"};ID3D11PixelShader** ps[]={&gCopy,&gBlurPS,&gGlassPS};
  for(int i=0;i<3;i++){if(!build(n[i],"ps_4_0",&b))return false;CHK(gDev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),0,ps[i]));b->Release();}
  D3D11_BUFFER_DESC bd={sizeof(CB),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};CHK(gDev->CreateBuffer(&bd,0,&gCbuf));
  D3D11_SAMPLER_DESC sd={};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=D3D11_FLOAT32_MAX;CHK(gDev->CreateSamplerState(&sd,&gSmp));
  D3D11_BLEND_DESC bl={};auto& r=bl.RenderTarget[0];r.BlendEnable=TRUE;r.SrcBlend=r.SrcBlendAlpha=D3D11_BLEND_ONE;r.DestBlend=r.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;
  r.BlendOp=r.BlendOpAlpha=D3D11_BLEND_OP_ADD;r.RenderTargetWriteMask=15;CHK(gDev->CreateBlendState(&bl,&gBlend));return true;
}
static bool GpuInit(){
  typedef HRESULT(WINAPI*DC)(IDXGIDevice*,REFIID,void**);
  CHK(D3D11CreateDevice(0,D3D_DRIVER_TYPE_HARDWARE,0,D3D11_CREATE_DEVICE_BGRA_SUPPORT,0,0,D3D11_SDK_VERSION,&gDev,0,&gCtx));
  IDXGIDevice* dd;IDXGIAdapter* ad;CHK(gDev->QueryInterface(IID_PPV_ARGS(&dd)));CHK(dd->GetAdapter(&ad));CHK(ad->GetParent(IID_PPV_ARGS(&gFac)));ad->Release();
  HMODULE m=LoadLibraryW(L"dcomp.dll");DC make=m?(DC)(void*)GetProcAddress(m,"DCompositionCreateDevice"):0;if(!make){GpuLog("dcomp",0);return false;}
  CHK(make(dd,IID_PPV_ARGS(&gDc)));dd->Release();return gGpu=GpuShaders();
}
static bool GpuAttach(GWin& g,HWND h){
  g.h=h;DXGI_SWAP_CHAIN_DESC1 d={};d.Width=d.Height=16;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
  d.BufferCount=2;d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;d.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
  CHK(gFac->CreateSwapChainForComposition(gDev,&d,0,&g.sc));CHK(gDc->CreateTargetForHwnd(h,TRUE,&g.tg));CHK(gDc->CreateVisual(&g.vis));
  CHK(g.vis->SetContent(g.sc));CHK(g.tg->SetRoot(g.vis));CHK(gDc->Commit());return true;
}
static void DropDup(){if(gDup){gDup->Release();gDup=0;}if(gScreen){gScreen->Release();gScreen=0;}gDupMon=0;}
// дублирование того монитора, на котором окно
static void EnsureDup(HWND h){
  HMONITOR mon=MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST);if(gDup&&mon==gDupMon)return;DropDup();
  // после отказа пробуем снова раз в 2 секунды, а не на каждом кадре
  static ULONGLONG next;static HRESULT last;if(GetTickCount64()<next)return;next=GetTickCount64()+2000;
  IDXGIDevice* dd;IDXGIAdapter* ad;gDev->QueryInterface(IID_PPV_ARGS(&dd));dd->GetAdapter(&ad);dd->Release();IDXGIOutput* o;
  for(UINT i=0;ad->EnumOutputs(i,&o)==S_OK;i++){DXGI_OUTPUT_DESC od;o->GetDesc(&od);
    if(od.Monitor==mon){IDXGIOutput1* o1;if(SUCCEEDED(o->QueryInterface(IID_PPV_ARGS(&o1)))){HRESULT hr=o1->DuplicateOutput(gDev,&gDup);if(FAILED(hr)){if(hr!=last)GpuLog("DuplicateOutput",hr);last=hr;}else{last=S_OK;next=0;gDupMon=mon;gOut=od.DesktopCoordinates;}o1->Release();}}
    o->Release();}
  ad->Release();
}
static bool Grab(){
  if(!gDup)return false;DXGI_OUTDUPL_FRAME_INFO fi;IDXGIResource* res=0;HRESULT hr=gDup->AcquireNextFrame(0,&fi,&res);
  if(hr==DXGI_ERROR_WAIT_TIMEOUT)return false;if(FAILED(hr)){DropDup();return false;}
  bool fresh=false;ID3D11Texture2D* t;
  if((fi.LastPresentTime.QuadPart||!gScreen)&&SUCCEEDED(res->QueryInterface(IID_PPV_ARGS(&t)))){
    if(!gScreen){D3D11_TEXTURE2D_DESC d;t->GetDesc(&d);d.MiscFlags=0;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;d.Usage=D3D11_USAGE_DEFAULT;gDev->CreateTexture2D(&d,0,&gScreen);}
    if(gScreen){gCtx->CopyResource(gScreen,t);fresh=true;}t->Release();}
  res->Release();gDup->ReleaseFrame();return fresh;
}
static void Pass(ID3D11RenderTargetView* rt,int w,int h,ID3D11ShaderResourceView* src,ID3D11PixelShader* ps,const CB& cb){
  ID3D11ShaderResourceView* none=0;gCtx->PSSetShaderResources(0,1,&none);gCtx->OMSetRenderTargets(1,&rt,0);
  D3D11_VIEWPORT v={0,0,(float)w,(float)h,0,1};gCtx->RSSetViewports(1,&v);gCtx->UpdateSubresource(gCbuf,0,0,&cb,0,0);
  gCtx->PSSetShaderResources(0,1,&src);gCtx->PSSetShader(ps,0,0);gCtx->Draw(3,0);
}
// размытие + стеклянные фигуры + слой с текстом; bg: что лежит под окном
static void Compose(GWin& g,ID3D11RenderTargetView* target){
  gCtx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);gCtx->VSSetShader(gVS,0,0);
  gCtx->PSSetConstantBuffers(0,1,&gCbuf);gCtx->PSSetSamplers(0,1,&gSmp);gCtx->OMSetBlendState(0,0,0xffffffff);
  float clear[4]={0,0,0,0};gCtx->ClearRenderTargetView(target,clear);
  if(!g.shapes.empty()){
    int w=max(1,g.w/4),h=max(1,g.ht/4);CB cb={};
    Pass(g.a.r,w,h,g.win.s,gCopy,cb);
    for(int i=0;i<3;i++){cb.size[2]=1.f/w;cb.size[3]=0;Pass(g.b.r,w,h,g.a.s,gBlurPS,cb);cb.size[2]=0;cb.size[3]=1.f/h;Pass(g.a.r,w,h,g.b.s,gBlurPS,cb);}
  }
  gCtx->OMSetBlendState(gBlend,0,0xffffffff);
  for(auto& s:g.shapes){CB cb={{s.x,s.y,s.w,s.h},{s.rad,s.white,s.top,s.bot},{(float)g.w,(float)g.ht,0,0}};Pass(target,g.w,g.ht,g.a.s,gGlassPS,cb);}
  CB cb={};Pass(target,g.w,g.ht,g.ui.s,gCopy,cb);
}
static bool GpuSize(GWin& g,int w,int h){
  if(g.w==w&&g.ht==h)return true;gCtx->OMSetRenderTargets(0,0,0);
  if(g.sc)CHK(g.sc->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0));
  if(!Make(g.win,w,h)||!Make(g.ui,w,h)||!Make(g.a,max(1,w/4),max(1,h/4))||!Make(g.b,max(1,w/4),max(1,h/4)))return false;
  g.w=w;g.ht=h;return true;
}
static void GpuRender(GWin& g){
  if(!g.sc||!IsWindowVisible(g.h)||IsIconic(g.h))return;
  if(!g.shapes.empty()){EnsureDup(g.h);Grab();
    if(gScreen){RECT r;GetWindowRect(g.h,&r);D3D11_TEXTURE2D_DESC d;gScreen->GetDesc(&d);
      int x=r.left-gOut.left,y=r.top-gOut.top;int l=max(0,x),t=max(0,y),rr=min((int)d.Width,x+g.w),bb=min((int)d.Height,y+g.ht);
      if(rr>l&&bb>t){D3D11_BOX box={(UINT)l,(UINT)t,0,(UINT)rr,(UINT)bb,1};gCtx->CopySubresourceRegion(g.win.t,0,l-x,t-y,0,gScreen,0,&box);}}}
  ID3D11Texture2D* back;ID3D11RenderTargetView* rt;
  if(FAILED(g.sc->GetBuffer(0,IID_PPV_ARGS(&back))))return;
  if(SUCCEEDED(gDev->CreateRenderTargetView(back,0,&rt))){Compose(g,rt);gCtx->OMSetRenderTargets(0,0,0);rt->Release();g.sc->Present(0,0);}
  back->Release();
}
// новый кадр экрана есть — перерисовать; если экран не менялся, ничего не делаем
static void GpuTick(){
  if(!gDup){for(auto& g:gWins)if(g.sc&&IsWindowVisible(g.h)&&!g.shapes.empty()){EnsureDup(g.h);break;}if(!gDup)return;}
  bool any=false;for(auto& g:gWins)if(g.sc&&IsWindowVisible(g.h)&&!IsIconic(g.h)&&!g.shapes.empty())any=true;
  if(any&&Grab())for(auto& g:gWins)GpuRender(g);
}
