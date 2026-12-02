// D3D9 post-processing before the SA-MP textdraw pool, on its render thread.
#ifndef ZS_ATMOSPHERE_H
#define ZS_ATMOSPHERE_H
#include <d3dcompiler.h>

static unsigned graphics_profile, graphics_strength=100, graphics_brightness=100;
static unsigned graphics_weather, graphics_region, graphics_hour;
static DWORD graphics_signal_at, atmosphere_drawn_at;

static int read_graphics_signal(const char *text) {
    if (memcmp(text,"!ZSG!",5)) return 0;
    unsigned value=0;
    for (unsigned i=5;i<10;i++) {
        if (text[i]<'0' || text[i]>'9') return 1;
        value=value*10+(unsigned)(text[i]-'0');
    }
    if (text[10] || value/10000>4 || value%100>23 || (value/100)%100>45) return 1;
    graphics_region=value/10000;
    graphics_weather=(value/100)%100;
    graphics_hour=value%100;
    graphics_signal_at=GetTickCount();
    return 1;
}

static const char atmosphere_hlsl[]=
    "sampler2D frame:register(s0);"
    "float4 scene:register(c0);"        // region tint, exposure
    "float4 effects:register(c1);"      // horizontal texel, vertical texel, strength, rain
    "float3 bright(float2 p){return max(tex2D(frame,p).rgb-0.64,0);}"
    "float4 onscreen(float2 p:TEXCOORD0):COLOR0 {"
    "float3 src=tex2D(frame,p).rgb;"
    "float2 d=effects.xy*2.5;"
    "float3 halo=bright(p+d)+bright(p-d)+bright(p+float2(d.x,-d.y))+bright(p+float2(-d.x,d.y));\n"
    "#ifdef DETAIL\n"
    "float2 a=effects.xy*6;"
    "halo+=0.55*(bright(p+float2(a.x,0))+bright(p-float2(a.x,0))+"
    "bright(p+float2(0,a.y*1.4))+bright(p-float2(0,a.y*1.4)));"
    "float3 nearby=0.5*(tex2D(frame,p+effects.xy).rgb+tex2D(frame,p-effects.xy).rgb);"
    "src+=0.10*(src-nearby);\n"
    "#endif\n"
    "float luminance=dot(src,float3(0.22,0.70,0.08));"
    "float contrast=1.12+0.08*effects.w;"
    "float3 graded=((lerp(src,luminance.xxx,0.28)-0.45)*contrast+0.45)*scene.rgb;"
    "graded+=halo*(0.09+0.045*effects.w);"
    "return float4(saturate(lerp(src,graded,effects.z)*scene.a),1);"
    "}";

typedef HRESULT (WINAPI *ZSCompile)(LPCVOID,SIZE_T,LPCSTR,const D3D_SHADER_MACRO*,ID3DInclude*,LPCSTR,LPCSTR,UINT,UINT,ID3DBlob**,ID3DBlob**);
static HRESULT compile_atmosphere(int detail,ID3DBlob **code) {
    static HMODULE compiler;
    static ZSCompile compile;
    static int tried;
    if (!tried) {
        tried=1;
        compiler=LoadLibraryExW(L"d3dcompiler_47.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (compiler) compile=(ZSCompile)(uintptr_t)GetProcAddress(compiler,"D3DCompile");
    }
    if (!compile) return E_NOINTERFACE;
    const D3D_SHADER_MACRO definitions[]={{"DETAIL","1"},{NULL,NULL}};
    return compile(atmosphere_hlsl,sizeof(atmosphere_hlsl)-1,"ZS Atmosphere",detail?definitions:NULL,NULL,
                   "onscreen",detail?"ps_3_0":"ps_2_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,code,NULL);
}

static IDirect3DDevice9 *shader_device;
static IDirect3DPixelShader9 *atmosphere_shader;
static int shader_tried;

static int atmosphere_device(IDirect3DDevice9 *device) {
    if (shader_device!=device) {
        if (atmosphere_shader) IDirect3DPixelShader9_Release(atmosphere_shader);
        atmosphere_shader=NULL;
        shader_device=device;
        shader_tried=0;
    }
    if (!shader_tried) {
        shader_tried=1;
        D3DCAPS9 caps;
        if (FAILED(IDirect3DDevice9_GetDeviceCaps(device,&caps))) return 0;
        if (caps.PixelShaderVersion<D3DPS_VERSION(2,0)) return 0;
        int detail=graphics_profile==2 && caps.PixelShaderVersion>=D3DPS_VERSION(3,0);
        ID3DBlob *code=NULL;
        if (FAILED(compile_atmosphere(detail,&code)) && detail) compile_atmosphere(0,&code);
        if (code) {
            IDirect3DDevice9_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code),&atmosphere_shader);
            ID3D10Blob_Release(code);
        }
    }
    return atmosphere_shader!=NULL;
}

static void draw_atmosphere(IDirect3DDevice9 *device) {
    if (!device || (graphics_profile!=1 && graphics_profile!=2) || !graphics_signal_at ||
        GetTickCount()-graphics_signal_at>5000 || FAILED(IDirect3DDevice9_TestCooperativeLevel(device)) ||
        !atmosphere_device(device)) return;

    IDirect3DSurface9 *target=NULL,*copy=NULL;
    IDirect3DTexture9 *texture=NULL;
    IDirect3DStateBlock9 *state=NULL;
    D3DVIEWPORT9 viewport;
    D3DSURFACE_DESC surface;
    if (FAILED(IDirect3DDevice9_GetViewport(device,&viewport)) ||
        FAILED(IDirect3DDevice9_GetRenderTarget(device,0,&target)) ||
        FAILED(IDirect3DSurface9_GetDesc(target,&surface)) ||
        viewport.X || viewport.Y || viewport.Width!=surface.Width || viewport.Height!=surface.Height ||
        surface.Width<320 || surface.Height<200) goto done;
    if (FAILED(IDirect3DDevice9_CreateStateBlock(device,D3DSBT_ALL,&state)) ||
        FAILED(IDirect3DDevice9_CreateTexture(device,surface.Width,surface.Height,1,D3DUSAGE_RENDERTARGET,
                                              surface.Format,D3DPOOL_DEFAULT,&texture,NULL)) ||
        FAILED(IDirect3DTexture9_GetSurfaceLevel(texture,0,&copy))) goto done;

    // Flush the world draw calls before copying the frame, then resume its scene.
    if (FAILED(IDirect3DDevice9_EndScene(device))) goto done;
    HRESULT copied=IDirect3DDevice9_StretchRect(device,target,NULL,copy,NULL,D3DTEXF_NONE);
    if (FAILED(IDirect3DDevice9_BeginScene(device)) || FAILED(copied)) goto done;

    static const float tint[5][3]={{1.04f,.99f,.93f},{.87f,.98f,1.06f},{1.04f,.94f,1.018f},
                                  {1.075f,1.004f,.87f},{.92f,1.04f,.958f}};
    float width=(float)surface.Width,height=(float)surface.Height;
    float effect_amount=(float)graphics_strength/100.0f;
    float light=(float)graphics_brightness/100.0f;
    float darkness=graphics_hour<6 || graphics_hour>=21 ? .87f : .98f;
    float rain=graphics_weather==8 || graphics_weather==16 ? 1.0f : 0.0f;
    const float constants[8]={tint[graphics_region][0],tint[graphics_region][1],tint[graphics_region][2],light*(1.0f+(darkness-1.0f)*effect_amount),
                              1.0f/width,1.0f/height,effect_amount,rain};
    const float vertices[][6]={{-.5f,-.5f,0,1,0,0},{width-.5f,-.5f,0,1,1,0},
                               {-.5f,height-.5f,0,1,0,1},{width-.5f,height-.5f,0,1,1,1}};
    IDirect3DDevice9_SetVertexShader(device,NULL);
    IDirect3DDevice9_SetFVF(device,D3DFVF_XYZRHW|D3DFVF_TEX1);
    IDirect3DDevice9_SetPixelShader(device,atmosphere_shader);
    IDirect3DDevice9_SetPixelShaderConstantF(device,0,constants,2);
    IDirect3DDevice9_SetTexture(device,0,(IDirect3DBaseTexture9 *)texture);
    IDirect3DDevice9_SetSamplerState(device,0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
    IDirect3DDevice9_SetSamplerState(device,0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
    IDirect3DDevice9_SetSamplerState(device,0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
    IDirect3DDevice9_SetSamplerState(device,0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZWRITEENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_STENCILENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHATESTENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SCISSORTESTENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_CULLMODE,D3DCULL_NONE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_FOGENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_COLORWRITEENABLE,15);
    if (SUCCEEDED(IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLESTRIP,2,vertices,sizeof(vertices[0]))))
        atmosphere_drawn_at=GetTickCount();
    IDirect3DStateBlock9_Apply(state);
done:
    if (state) IDirect3DStateBlock9_Release(state);
    if (copy) IDirect3DSurface9_Release(copy);
    if (texture) IDirect3DTexture9_Release(texture);
    if (target) IDirect3DSurface9_Release(target);
}

__declspec(dllexport) int WINAPI ZS_TestAtmosphere(int detail) {
    ID3DBlob *code=NULL;
    HRESULT hr=compile_atmosphere(detail,&code);
    int ok=SUCCEEDED(hr) && code && ID3D10Blob_GetBufferSize(code)>0 &&
        read_graphics_signal("!ZSG!30823") && graphics_region==3 && graphics_weather==8 && graphics_hour==23;
    if (code) ID3D10Blob_Release(code);
    return ok;
}
#endif
