// Direct3D readback fixture for the same pixels before and after the grade.
// This scene uses rectangles, so it runs without game assets.
#ifndef ZS_RENDER_FIXTURE_H
#define ZS_RENDER_FIXTURE_H
#define FIXTURE_WIDTH 320
#define FIXTURE_HEIGHT 240

static void fixture_rect(IDirect3DDevice9 *device,LONG l,LONG t,LONG r,LONG b,DWORD color) {
    D3DRECT rect={l,t,r,b};
    IDirect3DDevice9_Clear(device,1,&rect,D3DCLEAR_TARGET,color,1.f,0);
}
static void fixture_street(IDirect3DDevice9 *device,int scene) {
    static const DWORD sky[]={0xff918a77u,0xff26384cu,0xff788793u};
    static const DWORD ground[]={0xff57504au,0xff2c2a2bu,0xff444e56u};
    fixture_rect(device,0,0,320,240,sky[scene]);
    fixture_rect(device,0,105,320,240,ground[scene]);
    fixture_rect(device,0,119,106,240,scene==1?0xff3e3330u:0xff857664u);
    fixture_rect(device,242,119,320,240,scene==1?0xff423a39u:0xff7b7065u);
    fixture_rect(device,156,194,166,222,0xff977a54u);
    fixture_rect(device,158,146,164,169,0xff86785cu);
    fixture_rect(device,14,43,110,132,scene==1?0xff473832u:0xffa28d75u);
    fixture_rect(device,221,58,308,126,scene==1?0xff514237u:0xff8f7b66u);
    fixture_rect(device,25,66,50,87,0xff555b55u);
    fixture_rect(device,64,66,92,85,0xff635c57u);
    fixture_rect(device,25,74,50,79,0xff8e7257u);
    fixture_rect(device,66,70,92,75,0xff987a55u);
    fixture_rect(device,90,99,105,131,0xff58544du);
    fixture_rect(device,236,86,292,121,0xff4a4845u);
    fixture_rect(device,237,77,293,84,scene==0?0xff9d744eu:0xffffcb8eu);
    fixture_rect(device,194,72,198,163,0xff585b58u);
    fixture_rect(device,191,73,201,77,scene==0?0xffd6c298u:0xffffe0a1u);
    fixture_rect(device,116,174,140,188,0xff696653u);
    fixture_rect(device,122,168,135,174,0xff79725du);
    if (scene==2) {
        fixture_rect(device,172,173,222,182,0xff4f6978u);
        fixture_rect(device,187,203,232,207,0xff67747bu);
        fixture_rect(device,187,175,202,177,0xffc8b291u);
    }
}
static int save_graphics_fixture(IDirect3DDevice9 *device,IDirect3DSurface9 *target,IDirect3DSurface9 *readback) {
    static const char *signals[]={"!ZSG!00013","!ZSG!00023","!ZSG!00817"};
    enum { sheet_w=2*FIXTURE_WIDTH,sheet_h=3*FIXTURE_HEIGHT };
    size_t bytes=(size_t)sheet_w*sheet_h*4;
    unsigned char *sheet=(unsigned char *)malloc(bytes);
    if (!sheet) return 0;
    graphics_profile=2;
    graphics_strength=100;
    graphics_disabled=0;
    graphics_compare=0;
    int result=0;
    for (int scene=0;scene<3;scene++) {
        DWORD pixels[2];
        for (int variant=0;variant<2;variant++) {
            if (FAILED(IDirect3DDevice9_BeginScene(device))) goto done;
            fixture_street(device,scene);
            if (variant) {
                grade_at=0;
                read_graphics_signal(signals[scene]);
                draw_atmosphere(device);
            }
            if (FAILED(IDirect3DDevice9_EndScene(device)) ||
                FAILED(IDirect3DDevice9_GetRenderTargetData(device,target,readback))) goto done;
            if (variant && graphics_grade_state!=GRADE_ACTIVE) goto done;
            D3DLOCKED_RECT lock;
            if (FAILED(IDirect3DSurface9_LockRect(readback,&lock,NULL,D3DLOCK_READONLY))) goto done;
            const unsigned char *image=(const unsigned char *)lock.pBits;
            memcpy(&pixels[variant],image+37*lock.Pitch+148*4,sizeof pixels[0]);
            for (int y=0;y<FIXTURE_HEIGHT;y++) {
                memcpy(sheet+((scene*FIXTURE_HEIGHT+y)*sheet_w+variant*FIXTURE_WIDTH)*4,
                       image+y*lock.Pitch,FIXTURE_WIDTH*4);
            }
            IDirect3DSurface9_UnlockRect(readback);
        }
        if ((pixels[0]&0x00FFFFFFu)==(pixels[1]&0x00FFFFFFu)) goto done;
    }
    wchar_t path[MAX_PATH];
    DWORD length=GetEnvironmentVariableW(L"ZS_GRAPHICS_FIXTURE",path,MAX_PATH);
    if (length>0 && length<MAX_PATH) {
        HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if (file==INVALID_HANDLE_VALUE) goto done;
        BITMAPINFOHEADER header={sizeof(BITMAPINFOHEADER),sheet_w,-sheet_h,1,32,BI_RGB,(DWORD)bytes,0,0,0,0};
        BITMAPFILEHEADER bmp={0x4D42,(DWORD)(sizeof bmp+sizeof header+bytes),0,0,sizeof bmp+sizeof header};
        DWORD written;
        int ok=WriteFile(file,&bmp,sizeof bmp,&written,NULL) && written==sizeof bmp &&
               WriteFile(file,&header,sizeof header,&written,NULL) && written==sizeof header &&
               WriteFile(file,sheet,(DWORD)bytes,&written,NULL) && written==bytes;
        CloseHandle(file);
        if (!ok) goto done;
    }
    result=1;
done:
    if (atmosphere_shader) IDirect3DPixelShader9_Release(atmosphere_shader);
    atmosphere_shader=NULL;
    shader_device=NULL;
    shader_tried=0;
    free(sheet);
    return result;
}
#endif
