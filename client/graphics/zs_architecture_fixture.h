#ifndef ZS_ARCHITECTURE_FIXTURE_H
#define ZS_ARCHITECTURE_FIXTURE_H
// Draw the exact production meshes without a game camera or GTA assets.
static int render_architecture_fixture(IDirect3DDevice9 *device,IDirect3DSurface9 *target,IDirect3DSurface9 *readback) {
    enum { w=320,h=240,output_w=w*2,output_h=h*5 };
    DWORD size=(DWORD)output_w*output_h*4;
    unsigned char *sheet=(unsigned char *)malloc(size);
    if (!sheet) return 0;
    int result=0;
    for (int kind=1;kind<=5;kind++) {
        unsigned sizes[2];
        for (int detail=0;detail<2;detail++) {
            ZSMesh mesh={0};
            mesh.opacity=255;
            mesh.cosine=mesh.scale=1.f;
            mesh.day=detail?1.f:.79f;
            mesh.wet=detail?0.f:.19f;
            build_architecture(&mesh,kind,detail);
            if (!mesh.count || mesh.count%3 || mesh.count>ARCH_MESH_VERTICES) goto done;
            sizes[detail]=mesh.count;
            typedef struct {float x,y,z,rhw;DWORD rgb;} ProjectedVertex;
            ProjectedVertex projected[ARCH_MESH_VERTICES];
            const float scale=kind==2||kind==5?8.5f:14.f;
            for (unsigned i=0;i<mesh.count;i++) {
                ZSVisualVertex v=mesh.vertices[i];
                float depth=.54f+(v.x*.40f+v.y*.89f-v.z*.13f)*.022f;
                projected[i]=(ProjectedVertex){
                    150.f+(v.x*.89f-v.y*.40f)*scale,
                    202.f+(v.x*.19f+v.y*.32f-v.z)*scale,
                    fminf(.99f,fmaxf(.01f,depth)),1.f,v.diffuse};
            }
            static const DWORD backdrops[]={0xff978a76,0xff7a8d9d,0xff9e8194,0xff7e917b,0xffad9076};
            if (FAILED(IDirect3DDevice9_Clear(device,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,backdrops[kind-1],1.f,0)) ||
                FAILED(IDirect3DDevice9_BeginScene(device))) goto done;
            IDirect3DDevice9_SetPixelShader(device,NULL);
            IDirect3DDevice9_SetVertexShader(device,NULL);
            IDirect3DDevice9_SetFVF(device,D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
            IDirect3DDevice9_SetTexture(device,0,NULL);
            IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
            IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
            IDirect3DDevice9_SetTextureStageState(device,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
            IDirect3DDevice9_SetRenderState(device,D3DRS_CULLMODE,D3DCULL_NONE);
            IDirect3DDevice9_SetRenderState(device,D3DRS_LIGHTING,FALSE);
            IDirect3DDevice9_SetRenderState(device,D3DRS_ZENABLE,D3DZB_TRUE);
            IDirect3DDevice9_SetRenderState(device,D3DRS_ZWRITEENABLE,TRUE);
            IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,FALSE);
            HRESULT draw=IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLELIST,mesh.count/3,projected,sizeof projected[0]);
            if (FAILED(IDirect3DDevice9_EndScene(device)) || FAILED(draw) ||
                FAILED(IDirect3DDevice9_GetRenderTargetData(device,target,readback))) goto done;
            D3DLOCKED_RECT lock;
            if (FAILED(IDirect3DSurface9_LockRect(readback,&lock,NULL,D3DLOCK_READONLY))) goto done;
            unsigned changed=0;
            for (int y=0;y<h;y++) {
                const unsigned char *line=(const unsigned char *)lock.pBits+y*lock.Pitch;
                memcpy(sheet+(((kind-1)*h+y)*output_w+detail*w)*4,line,w*4);
                for (int x=0;x<w;x++) {
                    DWORD pixel;
                    memcpy(&pixel,line+x*4,4);
                    if ((pixel&0xFFFFFFu)!=(backdrops[kind-1]&0xFFFFFFu)) changed++;
                }
            }
            IDirect3DSurface9_UnlockRect(readback);
            if (changed<160) goto done;
        }
        if (sizes[1]<=sizes[0]) goto done;
    }
    wchar_t path[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"ZS_ARCHITECTURE_FIXTURE",path,MAX_PATH);
    if (n>0 && n<MAX_PATH) {
        HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if (file==INVALID_HANDLE_VALUE) goto done;
        BITMAPINFOHEADER header={sizeof(BITMAPINFOHEADER),output_w,-output_h,1,32,BI_RGB,size,0,0,0,0};
        BITMAPFILEHEADER bmp={0x4D42,sizeof bmp+sizeof header+size,0,0,sizeof bmp+sizeof header};
        DWORD written;
        int ok=WriteFile(file,&bmp,sizeof bmp,&written,NULL) && written==sizeof bmp &&
               WriteFile(file,&header,sizeof header,&written,NULL) && written==sizeof header &&
               WriteFile(file,sheet,size,&written,NULL) && written==size;
        CloseHandle(file);
        if (!ok) goto done;
    }
    result=1;
done:
    free(sheet);
    return result;
}
#endif
