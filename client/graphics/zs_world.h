// Local render-only objects use the normal world depth buffer. The server
// publishes bounded locations, never rendering commands or game bytes.
#ifndef ZS_WORLD_H
#define ZS_WORLD_H
#include <math.h>
#include <stdlib.h>

#define ZS_VISUAL_MAX 18
#define ZS_VISUAL_TEXT 760
typedef struct { float x,y,z; } ZSVec;
typedef struct { int kind,angle; ZSVec p; float size; } ZSVisual;
typedef struct { float x,y,z; DWORD diffuse; } ZSVisualVertex;
static ZSVisual visual_points[ZS_VISUAL_MAX];
static char visual_source[ZS_VISUAL_TEXT];
static unsigned visual_wet,visual_count,graphics_world=1;
static DWORD visual_seen, world_drawn_at;
static unsigned world_effect_draws;

static void clear_visual(void) {
    visual_seen=0;
    visual_count=0;
    visual_source[0]=0;
}

static int visual_number(const char **input,int *value,char delimiter) {
    const char *start=*input,*cur=start;
    int minus=*cur=='-';
    if (minus) cur++;
    int number=0,digits=0;
    while (*cur>='0' && *cur<='9' && digits<6) {
        number=number*10+(*cur++-'0');
        ++digits;
    }
    if (!digits || *cur!=delimiter) return 0;
    *input=cur+1;
    *value=minus?-number:number;
    return 1;
}

static int read_world_signal(const char *text) {
    if (memcmp(text,"!ZSV!",5)) return 0;
    size_t length=strnlen(text,ZS_VISUAL_TEXT);
    if (length==ZS_VISUAL_TEXT) {clear_visual();return 1;}
    if (!strcmp(text,visual_source)) {visual_seen=GetTickCount();return 1;}
    const char *scan=text+5;
    ZSVisual points[ZS_VISUAL_MAX];
    unsigned count=0;
    int wet=0;
    if (!visual_number(&scan,&wet,';') || wet<0 || wet>9) {clear_visual();return 1;}
    while (*scan) {
        int k,x,y,z,angle,size;
        if (count==ZS_VISUAL_MAX || !visual_number(&scan,&k,',') || !visual_number(&scan,&x,',') ||
            !visual_number(&scan,&y,',') || !visual_number(&scan,&z,',') || !visual_number(&scan,&angle,',') ||
            !visual_number(&scan,&size,';') || k<1 || k>18 || abs(x)>=30000 || abs(y)>=30000 ||
            z< -10000 || z>170000 || angle<0 || angle>=360 || size<2 || size>270) {
            clear_visual();
            return 1;
        }
        points[count++]=(ZSVisual){k,angle,{x*.1f,y*.1f,z*.01f},size*.1f};
    }
    memcpy(visual_points,points,count*sizeof(points[0]));
    visual_wet=(unsigned)wet;
    visual_count=count;
    memcpy(visual_source,text,length+1);
    visual_seen=GetTickCount();
    return 1;
}

static ZSVisualVertex visual_vertex(ZSVec p,DWORD color) { return (ZSVisualVertex){p.x,p.y,p.z,color}; }
static ZSVec visual_offset(ZSVec p,ZSVec direction,float distance) {
    return (ZSVec){p.x+direction.x*distance,p.y+direction.y*distance,p.z+direction.z*distance};
}

#include "zs_landmarks.h"

static void visual_disk(IDirect3DDevice9 *device,ZSVec p,ZSVec basis,ZSVec side,float wide,float height,DWORD color) {
    const unsigned sides=14;
    ZSVisualVertex vertices[16];
    vertices[0]=visual_vertex(p,color);
    for (unsigned i=0;i<=sides;i++) {
        float phase=(float)i*(6.283185307f/(float)sides);
        ZSVec edge=visual_offset(visual_offset(p,basis,cosf(phase)*wide),side,sinf(phase)*height);
        vertices[i+1]=visual_vertex(edge,color&0x00FFFFFFu);
    }
    if (SUCCEEDED(IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLEFAN,sides,vertices,sizeof(vertices[0])))) world_effect_draws++;
}

static void visual_beam(IDirect3DDevice9 *device,const ZSVisual *v,ZSVec ahead,ZSVec side,float phase,int fog) {
    const int slices=8;
    DWORD color=v->kind==9 ? 0x00F2CA83u : 0x00CDDEF5u;
    ZSVec end=visual_offset(v->p,ahead,v->size);
    end.z-=v->size*(v->kind==9?.22f:.085f);
    float spread=v->size*(v->kind==9?.21f:.15f);
    unsigned opacity=(unsigned)(fog?23:9);
    opacity=(unsigned)(opacity*(.6f+.4f*phase));
    for (int i=0;i<slices;i++) {
        float angle=6.283185307f*(float)i/(float)slices;
        ZSVec plane={side.x*cosf(angle),side.y*cosf(angle),sinf(angle)};
        ZSVec beam_start=visual_offset(v->p,ahead,v->size*.15f);
        ZSVec middle=visual_offset(v->p,ahead,v->size*.53f);
        beam_start.z-=(v->p.z-end.z)*.15f;
        middle.z-=(v->p.z-end.z)*.53f;
        ZSVisualVertex vertices[]={
            visual_vertex(beam_start,color|(opacity<<24)),
            visual_vertex(visual_offset(middle,plane,-spread*.48f),color),
            visual_vertex(middle,color|((opacity/2u)<<24)),
            visual_vertex(visual_offset(end,plane,-spread),color),
            visual_vertex(end,color),
            visual_vertex(visual_offset(middle,plane,spread*.48f),color),
            visual_vertex(middle,color|((opacity/3u)<<24)),
            visual_vertex(visual_offset(end,plane,spread),color)
        };
        IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLESTRIP,6,vertices,sizeof(vertices[0]));
    }
}

static void visual_rain(IDirect3DDevice9 *device,const ZSVisual *v,ZSVec ahead,ZSVec side,float clock,float strength) {
    ZSVisualVertex rain[24];
    DWORD opacity=(DWORD)(strength*64.0f);
    for (unsigned i=0;i<12;i++) {
        float phase=fmodf(clock*2.2f+.171f*(float)i,1.0f);
        float distance=v->size*(.23f+.056f*(float)i);
        ZSVec spot=visual_offset(v->p,ahead,distance);
        spot=visual_offset(spot,side,sinf((float)i*2.19f)*distance*.12f);
        spot.z+=distance*.10f*(1.0f-phase*2.0f);
        ZSVec bottom=spot;
        bottom.z-=.12f+distance*.012f;
        rain[i*2]=visual_vertex(spot,0x00D2E9FFu);
        rain[i*2+1]=visual_vertex(bottom,(opacity<<24)|0x00D2E9FFu);
    }
    IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_LINELIST,12,rain,sizeof(rain[0]));
}

static void visual_body_dirt(IDirect3DDevice9 *device,const ZSVisual *v,ZSVec ahead,ZSVec side) {
    float length=v->size,halfwidth=fminf(.92f,fmaxf(.63f,length*.44f));
    DWORD color=graphics_region==3?0x4E9B7451u:0x4B5D4C39u;
    for (int sign=-1;sign<=1;sign+=2) {
        ZSVec centre=visual_offset(v->p,side,(float)sign*halfwidth);
        const ZSVec vertical={0,0,1};
        visual_disk(device,centre,ahead,vertical,length,.155f,color);
    }
}

static void draw_street_effect(IDirect3DDevice9 *device,const ZSVisual *v,ZSVec ahead,ZSVec side,
                               ZSVec camera_right,ZSVec camera_up,float clock,float strength) {
    static const DWORD lamp[]={0x00EDB362u,0x009BB9CFu,0x00D687C0u,0x00EAB278u,0x00C4C9A1u};
    ZSVec p=v->p;
    float wet=visual_wet/9.0f;
    DWORD alpha;
    switch (v->kind) {
    case 10:
        alpha=(DWORD)(strength*(v->size<3.0f?87.0f:133.0f));
        IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
        visual_disk(device,p,ahead,side,v->size,v->size*.62f,(alpha<<24)|(v->size<3.0f?0x00DDD9C5u:lamp[graphics_region]));
        if (v->size>=7.0f) visual_disk(device,p,ahead,side,v->size*.68f,v->size*.36f,((alpha/2u)<<24)|0x00EFCC8Cu);
        IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        break;
    case 11:
        alpha=(DWORD)(strength*wet*126.0f);
        visual_disk(device,p,ahead,side,v->size,v->size*.74f,(alpha<<24)|0x00162429u);
        break;
    case 15:
        alpha=(DWORD)(strength*wet*157.0f);
        visual_disk(device,p,ahead,side,v->size,v->size*.53f,(alpha<<24)|0x00253541u);
        p=visual_offset(p,side,v->size*.13f);
        p.z+=.014f;
        visual_disk(device,p,ahead,side,v->size*.69f,v->size*.18f,((alpha/3u)<<24)|0x009EB3BCu);
        if (visual_wet>=8) {
            float ripple=fmodf(clock*1.25f+p.x*.01f+3.0f,1.0f);
            if (ripple<0) ripple+=1;
            alpha=(DWORD)((1.0f-ripple)*strength*70.0f);
            visual_disk(device,p,ahead,side,ripple*.52f+.08f,ripple*.39f+.07f,(alpha<<24)|0x00AFC3CFu);
        }
        break;
    case 12:
    case 14: {
        const int fog=v->kind==12, wisps=graphics_profile==2?4:2;
        for (int i=0;i<wisps;i++) {
            float phase=fmodf(clock*(fog?.11f:.30f)+i*.38f,1.0f);
            ZSVec drift=visual_offset(p,ahead,(phase-.5f)*v->size*2.1f);
            drift=visual_offset(drift,side,(i%2?1.0f:-1.0f)*v->size*.28f);
            drift.z+=(fog?.4f:.24f)*sinf(phase*3.1416f);
            alpha=(DWORD)(strength*(fog?92.0f:89.0f)*sinf(phase*3.1416f));
            visual_disk(device,drift,camera_right,camera_up,v->size*.67f,
                        v->size*(fog?.126f:.08f),(alpha<<24)|(fog?0x00AFBEC0u:0x00BA9367u));
        }
        break;
    }
    case 16: // Light from a visible sign. Its colour is reused by the wet surface.
        IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
        visual_disk(device,p,camera_right,camera_up,v->size*.64f,v->size*.23f,((DWORD)(132.f*strength)<<24)|0x00E892CFu);
        visual_disk(device,p,camera_right,camera_up,v->size*.38f,v->size*.061f,((DWORD)(179.f*strength)<<24)|0x00FFC8E9u);
        IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        break;
    case 17: // Distant heat haze, kept above the road and away from the HUD.
        if (graphics_profile==2) {
            for (int i=0;i<3;i++) {
                ZSVec line=visual_offset(p,ahead,(float)i*1.6f);
                line.z+=sinf(clock*3.4f+(float)i)*.14f;
                visual_disk(device,line,camera_right,camera_up,v->size*.6f,.13f,((DWORD)(37.f*strength)<<24)|0x00E8C39Au);
            }
        }
        break;
    case 18: // A local glossy reflection tied to the light, with terrain depth.
        if (visual_wet<3) break;
        IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
        for (int i=0;i<3;i++) {
            ZSVec streak=visual_offset(p,ahead,(i-1)*v->size*.17f);
            streak.z+=.013f;
            float ripple=.66f+.34f*sinf(clock*2.1f+i*1.9f);
            alpha=(DWORD)(strength*wet*(i==1?78.f:32.f)*ripple);
            visual_disk(device,streak,ahead,side,v->size*.55f,v->size*.19f,
                        (alpha<<24)|(graphics_region==2?0x00ECA4DBu:0x00BCD2DDu));
        }
        IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        break;
    case 13:
        for (int wheel=-1;wheel<=1;wheel+=2) {
            for (int i=0;i<(graphics_profile==2?4:2);i++) {
                float phase=fmodf(clock*3.1f+i*.27f+(wheel+1)*.13f,1.0f);
                ZSVec spray=visual_offset(p,ahead,-phase*v->size);
                spray=visual_offset(spray,side,wheel*(.72f+.53f*phase));
                spray.z+=sinf(phase*3.1416f)*.53f;
                alpha=(DWORD)(strength*wet*(1.0f-phase)*132.0f);
                visual_disk(device,spray,camera_right,camera_up,.12f+phase*.39f,.10f+phase*.27f,(alpha<<24)|0x00B4CCD4u);
            }
        }
        break;
    }
}

static int visual_matrices(IDirect3DDevice9 *device,D3DMATRIX *view,D3DMATRIX *proj) {
    if (FAILED(IDirect3DDevice9_GetTransform(device,D3DTS_VIEW,view)) ||
        FAILED(IDirect3DDevice9_GetTransform(device,D3DTS_PROJECTION,proj))) return 0;
    const float *a=(const float *)view,*b=(const float *)proj;
    for (unsigned i=0;i<16;i++) if (!isfinite(a[i]) || !isfinite(b[i])) return 0;
    return fabsf(proj->_34)>.5f && fabsf(proj->_44)<.1f && fabsf(view->_44-1.0f)<.04f &&
           fabsf(view->_41)+fabsf(view->_42)+fabsf(view->_43)>1.0f;
}

#include "zs_scene_lighting.h"

static void draw_world_graphics(IDirect3DDevice9 *device) {
    DWORD now=GetTickCount();
    if (arch_seen && now-arch_seen>1600) clear_architecture();
    int scene_ready=arch_seen!=0;
    int street_ready=graphics_profile>0 && visual_count && visual_seen && now-visual_seen<=1550;
    if (!device || !graphics_world || graphics_profile==3 || !graphics_strength ||
        (!scene_ready && !street_ready) || FAILED(IDirect3DDevice9_TestCooperativeLevel(device))) return;

    D3DMATRIX view,proj;
    IDirect3DSurface9 *depth=NULL;
    if (!visual_matrices(device,&view,&proj) || FAILED(IDirect3DDevice9_GetDepthStencilSurface(device,&depth))) return;
    IDirect3DSurface9_Release(depth);
    IDirect3DStateBlock9 *state=NULL;
    D3DMATRIX world={0};
    world._11=world._22=world._33=world._44=1;
    if (FAILED(IDirect3DDevice9_CreateStateBlock(device,D3DSBT_ALL,&state))) return;
    world_effect_draws=0;arch_drawn_count=0;
    IDirect3DDevice9_SetTransform(device,D3DTS_WORLD,&world);
    IDirect3DDevice9_SetVertexShader(device,NULL);
    IDirect3DDevice9_SetPixelShader(device,NULL);
    IDirect3DDevice9_SetFVF(device,D3DFVF_XYZ|D3DFVF_DIFFUSE);
    IDirect3DDevice9_SetTexture(device,0,NULL);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(device,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZENABLE,D3DZB_TRUE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZWRITEENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHATESTENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,TRUE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    IDirect3DDevice9_SetRenderState(device,D3DRS_BLENDOP,D3DBLENDOP_ADD);
    IDirect3DDevice9_SetRenderState(device,D3DRS_CULLMODE,D3DCULL_NONE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_FOGENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_LIGHTING,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_STENCILENABLE,FALSE);

    const ZSVec camera_right={view._11,view._21,view._31};
    const ZSVec camera_up={view._12,view._22,view._32};
    const ZSVec cam={
        -(view._41*view._11+view._42*view._12+view._43*view._13),
        -(view._41*view._21+view._42*view._22+view._43*view._23),
        -(view._41*view._31+view._42*view._32+view._43*view._33)};
    float clock=(float)(now%60000u)*.001f;
    float strength=(float)graphics_strength*.01f;
    if (scene_ready) {
        draw_architecture(device,cam);
        draw_weather_sky(device,cam,camera_right,camera_up,clock);
        draw_room_lighting(device,camera_right,camera_up);
    }
    for (unsigned i=0;street_ready && !arch_room && i<visual_count;i++) {
        const ZSVisual *v=&visual_points[i];
        float angle=(float)v->angle*.01745329252f;
        ZSVec p=v->p,ahead={-sinf(angle),cosf(angle),0},side={ahead.y,-ahead.x,0};
        if (v->kind>=10) {
            draw_street_effect(device,v,ahead,side,camera_right,camera_up,clock,strength);
        } else if (v->kind==1) {
            if (graphics_disabled&FX_CONTACT) continue;
            DWORD alpha=(DWORD)(strength*100.0f);
            visual_disk(device,p,ahead,side,v->size,v->size>.9f?v->size*.57f:v->size*.77f,alpha<<24);
        } else if (v->kind==2 || v->kind==9) {
            if (graphics_profile!=2) continue;
            int fog=graphics_weather==8 || graphics_weather==9 || graphics_weather==16 || graphics_weather==19;
            IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
            visual_beam(device,v,ahead,side,strength,fog);
            if (graphics_weather==8 || graphics_weather==16) visual_rain(device,v,ahead,side,clock,strength);
            IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        } else if (v->kind==3 && visual_wet>0) {
            float dx=cam.x-p.x,dy=cam.y-p.y,len=sqrtf(dx*dx+dy*dy);
            if (len>1.0f) {
                ahead=(ZSVec){dx/len,dy/len,0};
                side=(ZSVec){ahead.y,-ahead.x,0};
            }
            DWORD alpha=(DWORD)(strength*(float)visual_wet*(graphics_hour<6||graphics_hour>=21 ? 8.0f:3.5f));
            IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
            visual_disk(device,p,ahead,side,v->size,v->size*.40f,(alpha<<24)|0x00ABA89Cu);
            ZSVec bead=visual_offset(p,side,v->size*.29f);
            visual_disk(device,bead,ahead,side,v->size*.68f,v->size*.14f,((alpha/2)<<24)|0x00B6C8DFu);
            IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        } else if (v->kind==8) {
            visual_body_dirt(device,v,ahead,side);
        } else if (v->kind>=4 && v->kind<=7) {
            static const DWORD colors[]={0x00B49A77u,0x00D9E3E9u,0x00FFC568u,0x0078888Au};
            int layers=graphics_profile==2?6:3;
            if (v->kind==6) IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
            for (int j=0;j<layers;j++) {
                float life=fmodf(clock*(v->kind==6?2.7f:.76f)+.317f*(float)j+.71f*(float)i,1.0f);
                ZSVec drift=visual_offset(p,side,sinf((float)j*6.2f+life)*life*v->size);
                drift.z+=life*v->size*(v->kind==6?2.0f:1.5f);
                float spread=v->size*(v->kind==6?.08f:(.30f+.64f*life));
                DWORD alpha=(DWORD)(strength*(1.0f-life)*(v->kind==6?150.0f:45.0f));
                visual_disk(device,drift,camera_right,camera_up,spread,spread*.78f,(alpha<<24)|colors[v->kind-4]);
            }
            if (v->kind==6) IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        }
    }
    IDirect3DStateBlock9_Apply(state);
    IDirect3DStateBlock9_Release(state);
    if (world_effect_draws || arch_drawn_count) world_drawn_at=now;
}

typedef IDirect3D9 * (WINAPI *ZSCreateD3D9)(UINT);
#include "zs_render_fixture.h"
#include "zs_architecture_fixture.h"

__declspec(dllexport) int WINAPI ZS_TestWorldDepth(void) {
    HMODULE dll=LoadLibraryExW(L"d3d9.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return 2;
    ZSCreateD3D9 create=(ZSCreateD3D9)(uintptr_t)GetProcAddress(dll,"Direct3DCreate9");
    IDirect3D9 *d3d=create?create(D3D_SDK_VERSION):NULL;
    HWND window=CreateWindowExW(0,L"STATIC",L"World graphics test",WS_POPUP,0,0,320,240,NULL,NULL,NULL,NULL);
    IDirect3DDevice9 *device=NULL;
    IDirect3DSurface9 *target=NULL,*readback=NULL;
    int result=2;
    if (!d3d || !window) goto done;
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth=320;
    pp.BackBufferHeight=240;
    pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    pp.hDeviceWindow=window;
    pp.EnableAutoDepthStencil=TRUE;
    pp.AutoDepthStencilFormat=D3DFMT_D16;
    if (FAILED(IDirect3D9_CreateDevice(d3d,D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
                                        D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device))) goto done;
    result=0;
    D3DMATRIX view={0},proj={0};
    view._11=view._22=view._44=1.0f;
    view._33=-1.0f;view._43=9.0f;
    proj._11=proj._22=1.8f;
    proj._33=1.001f;proj._34=1;proj._43=-0.1f;
    if (FAILED(IDirect3DDevice9_SetTransform(device,D3DTS_VIEW,&view)) ||
        FAILED(IDirect3DDevice9_SetTransform(device,D3DTS_PROJECTION,&proj)) ||
        FAILED(IDirect3DDevice9_GetRenderTarget(device,0,&target)) ||
        FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(device,320,240,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,NULL))) goto done;
    graphics_profile=2;
    for (int sample=0;sample<5;sample++) {
        int occluded=sample==1 || sample==4;
        float scene_depth=occluded?.5f:1.0f;
        if (FAILED(IDirect3DDevice9_Clear(device,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0x00C0C0C0,scene_depth,0)) ||
            FAILED(IDirect3DDevice9_BeginScene(device))) goto done;
        static const char *scenes[]={
            "!ZSV!0;1,0,0,0,0,20;","!ZSV!0;1,0,0,0,0,20;",
            "!ZSV!0;10,0,0,0,0,58;","!ZSV!9;11,0,0,0,0,60;15,0,0,0,0,24;",
            "!ZSV!9;11,0,0,0,0,60;15,0,0,0,0,24;"
        };
        read_world_signal(scenes[sample]);
        draw_world_graphics(device);
        clear_visual();
        if (FAILED(IDirect3DDevice9_EndScene(device)) ||
            FAILED(IDirect3DDevice9_GetRenderTargetData(device,target,readback))) goto done;
        D3DLOCKED_RECT lock;
        if (FAILED(IDirect3DSurface9_LockRect(readback,&lock,NULL,D3DLOCK_READONLY))) goto done;
        const unsigned char *pixel=(const unsigned char *)lock.pBits+120*lock.Pitch+160*4;
        int ok;
        if (occluded) ok=pixel[0]==192 && pixel[1]==192 && pixel[2]==192;
        else if (sample==2) ok=pixel[1]>218 && pixel[2]>223;
        else ok=pixel[0]<175 && pixel[1]<175 && pixel[2]<175;
        IDirect3DSurface9_UnlockRect(readback);
        if (!ok) goto done;
    }
    result=save_graphics_fixture(device,target,readback) && render_architecture_fixture(device,target,readback);
done:
    if (readback) IDirect3DSurface9_Release(readback);
    if (target) IDirect3DSurface9_Release(target);
    if (device) IDirect3DDevice9_Release(device);
    if (d3d) IDirect3D9_Release(d3d);
    if (window) DestroyWindow(window);
    FreeLibrary(dll);
    return result;
}

__declspec(dllexport) int WINAPI ZS_TestWorldGraphics(void) {
    if (!read_architecture("!ZSA!0,1;2,24600,-17490,1520,90,12;") || arch_count!=1 ||
        arch_points[0].kind!=2 || arch_points[0].angle!=90 ||
        !read_architecture("!ZSA!5,1;8,24600,-17490,1520,0,10;") || arch_room!=5 || graphics_scene_room!=5 ||
        !read_architecture("!ZSA!7,1;") || arch_count || arch_room) return 0;
    clear_architecture();
    clear_visual();
    if (!read_world_signal("!ZSV!7;2,-21900,-23680,3100,90,120;1,4,5,12,0,6;15,4,5,12,0,24;") || visual_count!=3 ||
        visual_wet!=7 || visual_points[0].kind!=2 || visual_points[0].angle!=90 || visual_points[2].kind!=15) return 0;
    if (!read_world_signal("!ZSV!9;2,70000,0,0,0,4;") || visual_count) return 0;
    if (!read_world_signal("!ZSV!0;9,0,0,89,360,4;") || visual_count) return 0;
    return !read_world_signal("other") && read_world_signal("!ZSV!0;");
}
#endif
