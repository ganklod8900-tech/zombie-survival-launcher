// D3D9 post-processing before the SA-MP textdraw pool, on its render thread.
#ifndef ZS_ATMOSPHERE_H
#define ZS_ATMOSPHERE_H
#include <d3dcompiler.h>
#include <math.h>

static unsigned graphics_profile, graphics_strength=100, graphics_brightness=100;
static unsigned graphics_weather, graphics_region, graphics_hour;
static DWORD graphics_signal_at, atmosphere_drawn_at;
enum { GRADE_DISABLED=0, GRADE_WAITING, GRADE_HOOK, GRADE_DEVICE, GRADE_COMPILER, GRADE_VIEWPORT,
       GRADE_COPY, GRADE_DRAW, GRADE_ACTIVE };
enum { FX_GRADE=1, FX_BLOOM=2, FX_EDGES=4, FX_CONTACT=8, FX_ARCHITECTURE=16, FX_VEGETATION=32, FX_SKY=64 };
static unsigned graphics_disabled, graphics_grade_state, graphics_scene_room, graphics_scene_power;
static int graphics_compare, graphics_shader_profile;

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

// The five taps are shared by bloom, edge filtering and the detail pass.
static const char atmosphere_hlsl[]=
    "sampler2D frame:register(s0);"
    "float4 scene:register(c0);"       // region tint and adapted exposure
    "float4 controls:register(c1);"    // colour, glow, edge softening and detail
    "float4 pixel:register(c2);"       // texel size, saturation, contrast
    "float4 shadows:register(c3);"     // coloured shadows, grade strength
    "float luminance(float3 c){return dot(c,float3(.2126,.7152,.0722));}"
    "float4 onscreen(float2 p:TEXCOORD0):COLOR0 {"
    "float3 c=tex2D(frame,p).rgb;"
    "float3 west=tex2D(frame,p-float2(pixel.x,0)).rgb;"
    "float3 east=tex2D(frame,p+float2(pixel.x,0)).rgb;"
    "float3 north=tex2D(frame,p-float2(0,pixel.y)).rgb;"
    "float3 south=tex2D(frame,p+float2(0,pixel.y)).rgb;"
    "float3 nearby=(west+east+north+south)*.25;"
    "float l=luminance(c);"
    "float gx=abs(luminance(east-west)),gy=abs(luminance(south-north));"
    "float edge=saturate((max(gx,gy)-.09)*1.9);"
    "float3 axis=lerp((west+east)*.5,(north+south)*.5,step(gy,gx));"
    "c=lerp(c,axis,controls.z*edge);"
    "c+=clamp(c-nearby,-.16,.16)*controls.w*(1-edge);"
    "float3 mid=lerp(l.xxx,c,pixel.z);"
    "mid=(mid-.42)*pixel.w+.42;"
    "float3 colour=mid*scene.rgb+shadows.rgb*(1-l)*(1-l);"
    "colour=lerp(colour,1-(1-colour)*.77,saturate((max(colour.r,max(colour.g,colour.b))-.88)*3));"
    "c=lerp(c,colour,controls.x)*scene.a;"
    "float3 glow=max(nearby-.71,0);\n"
    "#ifdef DETAIL\n"
    "float2 d=pixel.xy*4;"
    "float3 wide=(tex2D(frame,p+d).rgb+tex2D(frame,p-d).rgb+"
    "tex2D(frame,p+float2(d.x,-d.y)).rgb+tex2D(frame,p+float2(-d.x,d.y)).rgb)*.25;"
    "glow=glow*.45+max(wide-.65,0)*.82;\n"
    "#endif\n"
    "return float4(saturate(c+glow*controls.y),1);"
    "}";

// Guaranteed low-instruction fallback for older ps_2_0 hardware.
static const char atmosphere_lite_hlsl[]=
    "sampler2D frame:register(s0);"
    "float4 scene:register(c0);float4 controls:register(c1);float4 pixel:register(c2);"
    "float4 onscreen(float2 p:TEXCOORD0):COLOR0 {"
    "float3 c=tex2D(frame,p).rgb;"
    "float3 glow=max((tex2D(frame,p+pixel.xy*2).rgb+tex2D(frame,p-pixel.xy*2).rgb)*.5-.69,0);"
    "float l=dot(c,float3(.2126,.7152,.0722));"
    "float3 grade=((lerp(l.xxx,c,pixel.z)-.42)*pixel.w+.42)*scene.rgb;"
    "return float4(saturate(lerp(c,grade,controls.x)*scene.a+glow*controls.y),1);"
    "}";

typedef struct { float r,g,b,exposure,saturation,contrast,shadow; } ZSGrade;
static ZSGrade current_grade;
static DWORD grade_at;

static ZSGrade target_grade(void) {
    static const float tint[][3]={{1.055f,1.00f,.94f},{.91f,1.00f,1.055f},
        {1.07f,.96f,1.025f},{1.08f,1.015f,.88f},{.94f,1.04f,.95f}};
    if (graphics_scene_room>0 && graphics_scene_room<=5) {
        static const ZSGrade rooms[]={
            {1.f,1.f,1.f,1.f,1.f,1.f,0.f},
            {.94f,1.025f,.99f,.99f,.91f,1.07f,.024f},
            {1.025f,1.02f,.92f,.97f,.89f,1.08f,.022f},
            {.90f,.98f,1.09f,.94f,.86f,1.12f,.040f},
            {1.055f,.93f,.91f,.91f,.89f,1.14f,.026f},
            {1.085f,1.01f,.89f,1.02f,.95f,1.07f,.019f}
        };
        ZSGrade room=rooms[graphics_scene_room];
        if (!graphics_scene_power) {room.exposure*=.87f;room.r+=.06f;room.b-=.04f;}
        return room;
    }
    unsigned h=graphics_hour;
    float night=(h>=21 || h<5)?1.f:(h==20 || h==5)?.65f:(h==19 || h==6)?.25f:0.f;
    float twilight=(h==18 || h==19 || h==6)?.45f:0.f;
    float damp=(graphics_weather==8 || graphics_weather==16)?1.f:0.f;
    // A broad, low-amplitude flash only during a local thunderstorm.
    float pulse=(float)(GetTickCount()%33700u);
    float lightning=damp && pulse<610.f ? .13f*sinf(pulse*.00515015f) : 0.f;
    const float *base=tint[graphics_region];
    return (ZSGrade){base[0]+twilight*.11f-night*.05f-damp*.035f, base[1]-night*.025f,
        base[2]+night*.075f+damp*.035f-twilight*.1f, 1.f-night*.16f-damp*.045f+lightning,
        .88f-night*.13f-damp*.13f, 1.09f+night*.06f, night*.039f+damp*.02f};
}
static ZSGrade smooth_grade(DWORD now) {
    ZSGrade goal=target_grade();
    DWORD elapsed=now-grade_at;
    if (!grade_at || elapsed>3500) current_grade=goal;
    else {
        const float weight=1.f-expf(-(float)elapsed/2200.f);
#define BLEND_GRADE(f) current_grade.f+=(goal.f-current_grade.f)*weight
        BLEND_GRADE(r); BLEND_GRADE(g); BLEND_GRADE(b); BLEND_GRADE(exposure);
        BLEND_GRADE(saturation); BLEND_GRADE(contrast); BLEND_GRADE(shadow);
#undef BLEND_GRADE
    }
    grade_at=now;
    return current_grade;
}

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
    const char *source=detail<0?atmosphere_lite_hlsl:atmosphere_hlsl;
    return compile(source,strlen(source),"ZS Atmosphere",detail==2?definitions:NULL,NULL,
                   "onscreen",detail<0?"ps_2_0":"ps_3_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,code,NULL);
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
        int detail=caps.PixelShaderVersion>=D3DPS_VERSION(3,0)?(int)graphics_profile:-1;
        ID3DBlob *code=NULL;
        if (FAILED(compile_atmosphere(detail,&code)) && detail>0) {
            detail=-1;
            compile_atmosphere(detail,&code);
        }
        graphics_shader_profile=detail<0?1:detail+1;
        if (code) {
            IDirect3DDevice9_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code),&atmosphere_shader);
            ID3D10Blob_Release(code);
        }
    }
    return atmosphere_shader!=NULL;
}

static void draw_atmosphere(IDirect3DDevice9 *device) {
    if (graphics_compare || (graphics_profile!=1 && graphics_profile!=2) ||
        (graphics_brightness==100 && (!graphics_strength || (graphics_disabled&7u)==7u))) {
        graphics_grade_state=GRADE_DISABLED;
        return;
    }
    graphics_grade_state=GRADE_WAITING;
    if (!graphics_scene_room && (!graphics_signal_at || GetTickCount()-graphics_signal_at>5000)) return;
    graphics_grade_state=GRADE_DEVICE;
    if (!device || FAILED(IDirect3DDevice9_TestCooperativeLevel(device))) return;
    graphics_grade_state=GRADE_COMPILER;
    if (!atmosphere_device(device)) return;

    IDirect3DSurface9 *target=NULL,*copy=NULL;
    IDirect3DTexture9 *texture=NULL;
    IDirect3DStateBlock9 *state=NULL;
    D3DVIEWPORT9 viewport;
    D3DSURFACE_DESC surface;
    graphics_grade_state=GRADE_VIEWPORT;
    if (FAILED(IDirect3DDevice9_GetViewport(device,&viewport)) ||
        FAILED(IDirect3DDevice9_GetRenderTarget(device,0,&target)) ||
        FAILED(IDirect3DSurface9_GetDesc(target,&surface)) ||
        viewport.X || viewport.Y || viewport.Width!=surface.Width || viewport.Height!=surface.Height ||
        surface.Width<320 || surface.Height<200) goto done;
    graphics_grade_state=GRADE_COPY;
    if (FAILED(IDirect3DDevice9_CreateStateBlock(device,D3DSBT_ALL,&state)) ||
        FAILED(IDirect3DDevice9_CreateTexture(device,surface.Width,surface.Height,1,D3DUSAGE_RENDERTARGET,
                                              surface.Format,D3DPOOL_DEFAULT,&texture,NULL)) ||
        FAILED(IDirect3DTexture9_GetSurfaceLevel(texture,0,&copy))) goto done;

    // Flush the world draw calls before copying the frame, then resume its scene.
    if (FAILED(IDirect3DDevice9_EndScene(device))) goto done;
    HRESULT copied=IDirect3DDevice9_StretchRect(device,target,NULL,copy,NULL,D3DTEXF_NONE);
    if (FAILED(IDirect3DDevice9_BeginScene(device)) || FAILED(copied)) goto done;

    const ZSGrade grade=smooth_grade(GetTickCount());
    float width=(float)surface.Width,height=(float)surface.Height;
    float strength=(float)graphics_strength/100.0f;
    float colour=(graphics_disabled&FX_GRADE)?0.f:strength;
    float exposure=(float)graphics_brightness/100.0f*(1.f+(grade.exposure-1.f)*colour);
    const float constants[]={
        grade.r,grade.g,grade.b,exposure,
        colour,(graphics_disabled&FX_BLOOM)?0.f:strength*.46f,
        (graphics_disabled&FX_EDGES)?0.f:strength*.42f,(graphics_disabled&FX_EDGES)?0.f:strength*.18f,
        1.f/width,1.f/height,grade.saturation,grade.contrast,
        -grade.shadow*.29f,grade.shadow*.28f,grade.shadow,0.f
    };
    const float vertices[][6]={{-.5f,-.5f,0,1,0,0},{width-.5f,-.5f,0,1,1,0},
                               {-.5f,height-.5f,0,1,0,1},{width-.5f,height-.5f,0,1,1,1}};
    IDirect3DDevice9_SetVertexShader(device,NULL);
    IDirect3DDevice9_SetFVF(device,D3DFVF_XYZRHW|D3DFVF_TEX1);
    IDirect3DDevice9_SetPixelShader(device,atmosphere_shader);
    IDirect3DDevice9_SetPixelShaderConstantF(device,0,constants,4);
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
    graphics_grade_state=GRADE_DRAW;
    if (SUCCEEDED(IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLESTRIP,2,vertices,sizeof(vertices[0])))) {
        atmosphere_drawn_at=GetTickCount();
        graphics_grade_state=GRADE_ACTIVE;
    }
    IDirect3DStateBlock9_Apply(state);
done:
    if (state) IDirect3DStateBlock9_Release(state);
    if (copy) IDirect3DSurface9_Release(copy);
    if (texture) IDirect3DTexture9_Release(texture);
    if (target) IDirect3DSurface9_Release(target);
}

__declspec(dllexport) int WINAPI ZS_TestAtmosphere(int detail) {
    ID3DBlob *code=NULL;
    HRESULT hr=compile_atmosphere(detail?2:-1,&code);
    int ok=SUCCEEDED(hr) && code && ID3D10Blob_GetBufferSize(code)>0 &&
        read_graphics_signal("!ZSG!30823") && graphics_region==3 && graphics_weather==8 && graphics_hour==23;
    if (code) ID3D10Blob_Release(code);
    return ok;
}
#endif
