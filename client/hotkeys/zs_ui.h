#ifndef ZS_UI_H
#define ZS_UI_H
#include <stdio.h>

static UINT ui_ready_message;

typedef struct {
    DWORD updated;
    float value;
} ZS_HudBar;
static ZS_HudBar hud_bars[4];

static int decode_bar(const char *payload, unsigned *row, unsigned *value, unsigned *width) {
    int end=0;
    return sscanf(payload,"%1u:%3u:%3u%n",row,value,width,&end)==3 && end && !payload[end] &&
        *row<4 && *value<=100 && *width>=120 && *width<=195;
}
static float hud_bar_progress(ZS_HudBar *bar, unsigned target, DWORD now) {
    DWORD elapsed=now-bar->updated;
    if (!bar->updated || elapsed>900) bar->value=(float)target;
    else {
        float fraction=(float)elapsed/105.0f;
        bar->value+=((float)target-bar->value)*fraction/(1.0f+fraction);
    }
    bar->updated=now;
    return bar->value;
}
static void draw_hud_bar(IDirect3DDevice9 *device, const char *payload, float x, float y) {
    unsigned row, value, width;
    D3DVIEWPORT9 vp;
    if (!device || !decode_bar(payload,&row,&value,&width) || FAILED(IDirect3DDevice9_GetViewport(device,&vp))) return;
    DWORD now=GetTickCount();
    float shown=hud_bar_progress(&hud_bars[row],value,now);
    if (shown<0.2f) return;
    const DWORD colors[]={0xFFE2AF66u,0xFF75C9D9u,0xFFD593E2u,0xFF91CFA8u};
    DWORD color=colors[row];
    if (row==2 ? value>=45 : value<=20) {
        DWORD tick=(now%1150)/5;
        DWORD alpha=165+(tick>115 ? 230-tick : tick)*90/115;
        color=(alpha<<24)|0x00F38071u;
    }

    float left=(float)vp.X+x*vp.Width/640.0f-0.5f;
    float top=(float)vp.Y+y*vp.Height/448.0f-0.5f;
    float right=left+width*vp.Width/640.0f*shown/100.0f;
    float bottom=top+3.0f*vp.Height/448.0f;
    struct {float x,y,z,rhw; DWORD color;} quad[]={
        {left,top,0,1,color},{right,top,0,1,color},{left,bottom,0,1,color},{right,bottom,0,1,color}
    };
    IDirect3DStateBlock9 *state=NULL;
    if (FAILED(IDirect3DDevice9_CreateStateBlock(device,D3DSBT_ALL,&state))) return;
    IDirect3DDevice9_SetVertexShader(device,NULL);
    IDirect3DDevice9_SetPixelShader(device,NULL);
    IDirect3DDevice9_SetFVF(device,D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    IDirect3DDevice9_SetTexture(device,0,NULL);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(device,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SCISSORTESTENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_FOGENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHATESTENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,TRUE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    IDirect3DDevice9_SetRenderState(device,D3DRS_CULLMODE,D3DCULL_NONE);
    IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLESTRIP,2,quad,sizeof(quad[0]));
    IDirect3DStateBlock9_Apply(state);
    IDirect3DStateBlock9_Release(state);
}

static void acknowledge_hud(IDirect3DDevice9 *device, const char *payload) {
    static unsigned last_nonce;
    static DWORD sent_at;
    unsigned nonce=0;
    int end=0;
    DWORD now=GetTickCount();
    if (!device || !ui_ready_message || sscanf(payload,"%8u%n",&nonce,&end)!=1 || !end ||
        payload[end] || !nonce || (nonce==last_nonce && (DWORD)(now-sent_at)<2000)) return;

    D3DVIEWPORT9 vp;
    if (FAILED(IDirect3DDevice9_GetViewport(device,&vp)) || vp.Width<320 || vp.Height<200) return;
    // Exercise the same glyph and Direct3D path that paints menu labels without
    // exposing the probe or any launcher messages on the game screen.
    RECT clipped={vp.X+vp.Width+2,vp.Y,vp.X+vp.Width+120,vp.Y+30};
    const wchar_t sample[]={0x041C,0x0435,0x043D,0x044E};
    if (!draw_font_label(device,sample,4,16,0,&clipped,0,0xFFFFFFFFu,1)) return;
    if (PostMessageW(game_window,ui_ready_message,(WPARAM)nonce,0)) {
        last_nonce=nonce;
        sent_at=now;
    }
}
#endif
